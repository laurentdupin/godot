/**************************************************************************/
/*  embedded_export.cpp                                                   */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "embedded_export.h"

#include "core/io/compression.h"
#include "core/io/dir_access.h"
#include "core/io/file_access.h"
#include "core/io/json.h"
#include "core/os/os.h"
#include "core/string/translation_server.h"
#include "core/version.h"
#include "editor/file_system/editor_paths.h"

namespace EmbeddedExport {
namespace {
// A signed Mac executable cannot carry extra data, so its app holds a separate file.
String archive_path() {
#ifdef MACOS_ENABLED
	const String resource = OS::get_singleton()->get_bundle_resource_dir().path_join("export_runtimes.bin");
	if (FileAccess::exists(resource)) {
		return resource;
	}
#endif
	return OS::get_singleton()->get_executable_path();
}

// The editor can carry a compressed overlay. Offsets are absolute so adding
// targets never requires scanning the executable or decompressing other files.
struct Archive {
	Dictionary bundles;
	String digest;
	uint64_t end = 0;

	Archive() {
		Ref<FileAccess> file = FileAccess::open(archive_path(), FileAccess::READ);
		if (file.is_null() || file->get_length() < 12) {
			return;
		}
		uint64_t tail = file->get_length();
#ifdef WINDOWS_ENABLED
		// Authenticode appends a certificate table after the aligned overlay.
		file->seek(0x3c);
		uint64_t pe = file->get_32();
		if (pe + 168 < tail) {
			file->seek(pe + 24);
			const int directory = file->get_16() == 0x20b ? 112 : 96;
			file->seek(pe + 24 + directory + 4 * 8);
			const uint64_t certificate = file->get_32();
			if (certificate >= 12 && certificate + file->get_32() == tail) {
				tail = certificate;
			}
		}
#endif
		file->seek(tail - 8);
		if (file->get_64() != 0x3130305058454447ULL) {
			return;
		}
		file->seek(tail - 12);
		const uint32_t size = file->get_32();
		ERR_FAIL_COND(size == 0 || size > 4194304 || size > tail - 12);
		end = tail - 12 - size;
		file->seek(end);
		const Vector<uint8_t> data = file->get_buffer(size);
		String json = String::utf8(reinterpret_cast<const char *>(data.ptr()), data.size());
		Dictionary index = JSON::parse_string(json);
		ERR_FAIL_COND_MSG(String(index.get("engine", "")) != GODOT_VERSION_HASH, "Embedded export engine revision mismatch.");
		bundles = index.get("bundles", Dictionary());
		digest = json.sha256_text();
	}
};

const Archive &archive() {
	static const Archive data;
	return data;
}

constexpr uint64_t CACHE_LIFETIME = 30 * 24 * 60 * 60;

String cache_root() {
	String cache;
	if (EditorPaths::get_singleton()) {
		cache = EditorPaths::get_singleton()->get_cache_dir();
	} else {
		// A project that the editor runs. Use the folder that EditorPaths would.
		const OS *os = OS::get_singleton();
		const String executable = os->get_executable_path().get_base_dir();
		if (FileAccess::exists(executable.path_join("._sc_")) || FileAccess::exists(executable.path_join("_sc_"))) {
			cache = executable.path_join("editor_data/cache");
		} else {
			cache = os->get_cache_path().path_join(os->get_godot_dir_name());
			if (os->get_cache_path() == os->get_data_path()) {
				cache = cache.path_join("cache");
			}
		}
	}
	return cache.path_join("embedded_exports");
}

String cache_directory(const String &p_name) {
	return cache_root().path_join(archive().digest).path_join(p_name);
}

bool erase(const String &p_directory) {
	Ref<DirAccess> dir = DirAccess::open(p_directory);
	const bool empty = dir.is_valid() && dir->erase_contents_recursive() == OK;
	dir.unref(); // Windows cannot remove a directory that is still open.
	return empty && DirAccess::remove_absolute(p_directory) == OK;
}

// A virus scanner or an indexer can briefly hold new files on Windows.
void erase_temporary(const String &p_directory) {
	for (int i = 0; i < 200 && DirAccess::exists(p_directory) && !erase(p_directory); i++) {
		OS::get_singleton()->delay_usec(50000);
	}
}

// Every editor build has its own cache. Remove those that no editor used for a
// month. Recent ones may belong to another editor that is exporting right now.
void prune_cache() {
	static bool pruned = false;
	if (pruned) {
		return;
	}
	pruned = true;
	const uint64_t now = OS::get_singleton()->get_unix_time();
	for (const String &digest : DirAccess::get_directories_at(cache_root())) {
		const String marker = cache_root().path_join(digest).path_join(".last_used");
		if (digest == archive().digest || !FileAccess::exists(marker)) {
			Ref<FileAccess> file = FileAccess::open(marker, FileAccess::WRITE);
			if (file.is_valid()) {
				file->store_string(itos(now));
			}
			continue;
		}
		const uint64_t used = FileAccess::get_file_as_string(marker).to_int();
		if (digest.length() == 64 && used > 0 && used + CACHE_LIFETIME < now) {
			erase(cache_root().path_join(digest));
		}
	}
}

bool unpack(const Dictionary &p_info, const String &p_path) {
	const int64_t size = p_info.get("size", 0);
	const int64_t packed_size = p_info.get("packed", 0);
	const int64_t offset = p_info.get("offset", -1);
	if (size <= 0 || size > INT32_MAX || packed_size <= 0 || packed_size > INT32_MAX ||
			offset < 0 || uint64_t(offset) > archive().end || uint64_t(packed_size) > archive().end - offset) {
		return false;
	}
	Ref<FileAccess> source = FileAccess::open(archive_path(), FileAccess::READ);
	ERR_FAIL_COND_V(source.is_null(), false);
	source->seek(offset);
	Vector<uint8_t> packed = source->get_buffer(packed_size);
	Vector<uint8_t> bytes;
	if (packed.size() != packed_size || bytes.resize(size) != OK ||
			Compression::decompress(bytes.ptrw(), size, packed.ptr(), packed_size, Compression::MODE_DEFLATE) != size) {
		return false;
	}
	Ref<FileAccess> out = FileAccess::open(p_path, FileAccess::WRITE);
	ERR_FAIL_COND_V(out.is_null(), false);
	return out->store_buffer(bytes);
}

bool verify(const Dictionary &p_files, const String &p_directory) {
	for (const KeyValue<Variant, Variant> &entry : p_files) {
		const String path = p_directory.path_join(entry.key);
		const Dictionary info = entry.value;
		const String hash = info.get("sha256", "");
		if (hash.length() != 64 || !FileAccess::exists(path) || FileAccess::get_sha256(path) != hash) {
			return false;
		}
	}
	return true;
}

// Other editors may export at the same time, so never replace files that they
// could be reading. Renaming a directory fails when the target has content.
bool publish(const Dictionary &p_files, const String &p_directory) {
	const String staging = p_directory + vformat(".%d.%d.tmp", OS::get_singleton()->get_process_id(), OS::get_singleton()->get_ticks_usec());
	bool ok = DirAccess::make_dir_recursive_absolute(staging) == OK;
	for (const KeyValue<Variant, Variant> &entry : p_files) {
		const String name = entry.key;
		ok = ok && name.is_valid_filename() && unpack(entry.value, staging.path_join(name));
	}
	bool published = false;
	// A virus scanner can briefly hold new files, which blocks the rename on Windows.
	for (int i = 0; ok && !published && i < 40; i++) {
		if (DirAccess::rename_absolute(staging, p_directory) == OK || verify(p_files, p_directory)) {
			published = true;
		} else if (DirAccess::exists(p_directory)) {
			const String damaged = staging + ".damaged";
			if (DirAccess::rename_absolute(p_directory, damaged) == OK) {
				erase_temporary(damaged);
				continue;
			}
		}
		if (!published) {
			OS::get_singleton()->delay_usec(50000);
		}
	}
	erase_temporary(staging);
	return published && verify(p_files, p_directory);
}
} // namespace

Dictionary describe(const String &p_name) {
	Dictionary info = archive().bundles.get(p_name, Dictionary());
	return info.duplicate(true);
}

bool has(const String &p_name) {
	return archive().bundles.has(p_name);
}

String check(const String &p_name, const Vector<String> &p_architectures, const String &p_configuration) {
	const Dictionary info = archive().bundles.get(p_name, Dictionary());
	if (info.is_empty()) {
		return String();
	}
#ifdef REAL_T_IS_DOUBLE
	const String precision = "double";
#else
	const String precision = "single";
#endif
	const String runtime_precision = info.get("precision", "single");
	if (runtime_precision != precision) {
		return vformat(TTR("The built-in template %s uses %s precision, but this editor uses %s precision."), p_name, runtime_precision, precision) + "\n";
	}
	const String supported = info.get("architecture", "");
	Vector<String> missing;
	for (const String &architecture : p_architectures) {
		if (!supported.split(",").has(architecture)) {
			missing.push_back(architecture);
		}
	}
	if (!missing.is_empty()) {
		return vformat(TTR("The built-in template %s does not support %s. It was built for: %s."), p_name, String(", ").join(missing), supported.replace(",", ", ")) + "\n";
	}
	const String configuration = info.get("configuration", "");
	if (!p_configuration.is_empty() && configuration != p_configuration && configuration != "both") {
		return vformat(TTR("The built-in template %s has no %s configuration."), p_name, p_configuration) + "\n";
	}
	return String();
}

String summarize(const String &p_os_name) {
	PackedStringArray result;
	for (const KeyValue<Variant, Variant> &entry : archive().bundles) {
		const Dictionary info = entry.value;
		const String platform = info.get("platform", "");
		if (info.has("upscaler")) {
			continue;
		}
		if (!p_os_name.is_empty() && platform != p_os_name.to_lower()) {
			continue;
		}
		String configuration = info.get("configuration", "");
		if (String(entry.key) == "android_source.zip") {
			configuration = "Gradle";
		} else if (configuration == "both") {
			configuration = "debug, release";
		}
		const String name = p_os_name.is_empty() ? platform.capitalize() + " " : String();
		result.push_back(vformat("%s%s (%s)", name, String(info.get("architecture", "")).replace(",", "+"), configuration));
	}
	result.sort();
	return String(", ").join(result);
}

String resolve(const String &p_name, String *r_error) {
	Dictionary info = archive().bundles.get(p_name, Dictionary());
	if (info.is_empty() || !p_name.is_valid_filename()) {
		return String();
	}
	const Dictionary files = info.get("files", Dictionary());
	const String dir = cache_directory(p_name);
	if (files.has(p_name) && (verify(files, dir) || publish(files, dir))) {
		prune_cache();
		return dir.path_join(p_name);
	}
	const String message = vformat("Failed to unpack or verify embedded export %s in %s.", p_name, dir);
	if (r_error) {
		*r_error += message + "\n";
	}
	ERR_PRINT(message);
	return String();
}

String find_library(const String &p_name) {
	return has(p_name) ? resolve(p_name) : String();
}

Vector<String> get_upscalers(const String &p_os_name, const String &p_architecture, const String &p_upscaler) {
	Vector<String> result;
	for (const KeyValue<Variant, Variant> &entry : archive().bundles) {
		const Dictionary info = entry.value;
		if (info.has("upscaler") && (p_upscaler.is_empty() || info["upscaler"] == p_upscaler) &&
				info.get("platform", "") == p_os_name.to_lower() && info.get("architecture", "") == p_architecture) {
			result.push_back(entry.key);
		}
	}
	return result;
}

Error copy_dependencies(const String &p_template, const String &p_destination) {
	const String name = p_template.get_file();
	Dictionary info = archive().bundles.get(name, Dictionary());
	if (info.is_empty() || p_template.get_base_dir() != cache_directory(name)) {
		return OK;
	}
	const Array dependencies = info.get("dependencies", Array());
	const Dictionary files = info["files"];
	Ref<DirAccess> da = DirAccess::create(DirAccess::ACCESS_FILESYSTEM);
	for (int i = 0; i < dependencies.size(); i++) {
		const String file = dependencies[i];
		ERR_FAIL_COND_V(!file.is_valid_filename() || !files.has(file), ERR_INVALID_DATA);
		const Error err = da->copy(p_template.get_base_dir().path_join(file), p_destination.path_join(file));
		ERR_FAIL_COND_V_MSG(err != OK, err, vformat("Unable to copy runtime dependency %s", file));
	}
	return OK;
}
} // namespace EmbeddedExport
