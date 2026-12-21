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
#include "core/version.h"
#include "editor/file_system/editor_paths.h"

namespace EmbeddedExport {
namespace {
// The editor can carry a compressed overlay. Offsets are absolute so adding
// targets never requires scanning the executable or decompressing other files.
struct Archive {
	Dictionary bundles;
	String digest;
	uint64_t end = 0;

	Archive() {
		Ref<FileAccess> file = FileAccess::open(OS::get_singleton()->get_executable_path(), FileAccess::READ);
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

String cache_directory(const String &p_name) {
	return EditorPaths::get_singleton()->get_cache_dir().path_join("embedded_exports").path_join(archive().digest).path_join(p_name);
}

bool extract(const Dictionary &p_info, const String &p_path) {
	const String hash = p_info.get("sha256", "");
	const int64_t size = p_info.get("size", 0);
	const int64_t packed_size = p_info.get("packed", 0);
	const int64_t offset = p_info.get("offset", -1);
	if (hash.length() != 64 || size <= 0 || size > INT32_MAX || packed_size <= 0 || packed_size > INT32_MAX ||
			offset < 0 || uint64_t(offset) > archive().end || uint64_t(packed_size) > archive().end - offset) {
		return false;
	}
	if (FileAccess::exists(p_path) && FileAccess::get_sha256(p_path) == hash) {
		return true;
	}
	Ref<FileAccess> source = FileAccess::open(OS::get_singleton()->get_executable_path(), FileAccess::READ);
	ERR_FAIL_COND_V(source.is_null(), false);
	source->seek(offset);
	Vector<uint8_t> packed = source->get_buffer(packed_size);
	Vector<uint8_t> bytes;
	if (packed.size() != packed_size || bytes.resize(size) != OK ||
			Compression::decompress(bytes.ptrw(), size, packed.ptr(), packed_size, Compression::MODE_DEFLATE) != size) {
		return false;
	}
	const String tmp = p_path + vformat(".%d.%d.tmp", OS::get_singleton()->get_process_id(), OS::get_singleton()->get_ticks_usec());
	Ref<FileAccess> out = FileAccess::open(tmp, FileAccess::WRITE);
	ERR_FAIL_COND_V(out.is_null(), false);
	out->store_buffer(bytes);
	out.unref();
	if (FileAccess::get_sha256(tmp) == hash && DirAccess::rename_absolute(tmp, p_path) == OK) {
		return true;
	}
	DirAccess::remove_absolute(tmp);
	// A second editor may already have published the same verified file.
	return FileAccess::exists(p_path) && FileAccess::get_sha256(p_path) == hash;
}
} // namespace

Dictionary describe(const String &p_name) {
	Dictionary info = archive().bundles.get(p_name, Dictionary());
	return info.duplicate(true);
}

String resolve(const String &p_name, String *r_error) {
	Dictionary info = archive().bundles.get(p_name, Dictionary());
	if (info.is_empty() || !p_name.is_valid_filename()) {
		return String();
	}
	Dictionary files = info.get("files", Dictionary());
	const String dir = cache_directory(p_name);
	if (files.has(p_name) && DirAccess::make_dir_recursive_absolute(dir) == OK) {
		bool ok = true;
		for (const KeyValue<Variant, Variant> &entry : files) {
			const String name = entry.key;
			if (!name.is_valid_filename() || !extract(entry.value, dir.path_join(name))) {
				ok = false;
				break;
			}
		}
		if (ok) {
			return dir.path_join(p_name);
		}
	}
	const String message = vformat("Failed to unpack or verify embedded export %s in %s.", p_name, dir);
	if (r_error) {
		*r_error += message + "\n";
	}
	ERR_PRINT(message);
	return String();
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
