/**************************************************************************/
/*  html_text_files.cpp                                                   */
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

#include "html_text_files.h"

#include "core/io/file_access.h"
#include "core/object/class_db.h"

// TextFile does not expose its text to scripts; these types do.
void HTMLFile::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_text"), &HTMLFile::_get_text_bind);
	ClassDB::bind_method(D_METHOD("set_text", "text"), &HTMLFile::_set_text_bind);
}

void CSSFile::_bind_methods() {
	ClassDB::bind_method(D_METHOD("get_text"), &CSSFile::_get_text_bind);
	ClassDB::bind_method(D_METHOD("set_text", "text"), &CSSFile::_set_text_bind);
}

static bool _is_html_extension(const String &p_extension) {
	return p_extension == "html" || p_extension == "htm";
}

Ref<Resource> ResourceFormatLoaderHTMLText::load(const String &p_path, const String &p_original_path, Error *r_error, bool p_use_sub_threads, float *r_progress, CacheMode p_cache_mode) {
	if (r_error) {
		*r_error = ERR_FILE_CANT_OPEN;
	}
	if (!FileAccess::exists(p_path)) {
		if (r_error) {
			*r_error = ERR_FILE_NOT_FOUND;
		}
		return Ref<Resource>();
	}

	const String extension = p_path.get_extension().to_lower();
	Ref<TextFile> file;
	if (_is_html_extension(extension)) {
		file = Ref<HTMLFile>(memnew(HTMLFile));
	} else if (extension == "css") {
		file = Ref<CSSFile>(memnew(CSSFile));
	} else {
		return Ref<Resource>();
	}

	const Error err = file->load_text(p_path);
	if (r_error) {
		*r_error = err;
	}
	ERR_FAIL_COND_V_MSG(err != OK, Ref<Resource>(), vformat("Cannot load text file '%s'.", p_path));
	// The script editor saves TextFiles to this path.
	file->set_file_path(p_original_path.is_empty() ? p_path : p_original_path);
	return file;
}

void ResourceFormatLoaderHTMLText::get_recognized_extensions(List<String> *p_extensions) const {
	p_extensions->push_back("html");
	p_extensions->push_back("htm");
	p_extensions->push_back("css");
}

bool ResourceFormatLoaderHTMLText::handles_type(const String &p_type) const {
	return p_type == "HTMLFile" || p_type == "CSSFile";
}

String ResourceFormatLoaderHTMLText::get_resource_type(const String &p_path) const {
	const String extension = p_path.get_extension().to_lower();
	if (_is_html_extension(extension)) {
		return "HTMLFile";
	}
	if (extension == "css") {
		return "CSSFile";
	}
	return String();
}

Error ResourceFormatSaverHTMLText::save(const Ref<Resource> &p_resource, const String &p_path, uint32_t p_flags) {
	Ref<TextFile> file = p_resource;
	ERR_FAIL_COND_V(file.is_null(), ERR_INVALID_PARAMETER);

	Error err;
	Ref<FileAccess> output = FileAccess::open(p_path, FileAccess::WRITE, &err);
	ERR_FAIL_COND_V_MSG(err != OK, err, vformat("Cannot save text file '%s'.", p_path));
	output->store_string(file->get_text());
	if (output->get_error() != OK && output->get_error() != ERR_FILE_EOF) {
		return ERR_CANT_CREATE;
	}
	return OK;
}

void ResourceFormatSaverHTMLText::get_recognized_extensions(const Ref<Resource> &p_resource, List<String> *p_extensions) const {
	if (Object::cast_to<HTMLFile>(*p_resource)) {
		p_extensions->push_back("html");
		p_extensions->push_back("htm");
	} else if (Object::cast_to<CSSFile>(*p_resource)) {
		p_extensions->push_back("css");
	}
}

bool ResourceFormatSaverHTMLText::recognize(const Ref<Resource> &p_resource) const {
	return Object::cast_to<HTMLFile>(*p_resource) || Object::cast_to<CSSFile>(*p_resource);
}
