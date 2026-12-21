/**************************************************************************/
/*  player_windows.cpp                                                    */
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

#include <windows.h>
#include <cstdio>

#pragma section("pck", read)
extern "C" {
__declspec(allocate("pck")) extern const char player_pack[8] = {};
#pragma comment(linker, "/include:player_pack")
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
	static wchar_t path[32768];
	const DWORD length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
	if (!length || length >= ARRAYSIZE(path)) {
		return 1;
	}
	wchar_t *name = wcsrchr(path, L'\\');
	if (!name || wcscpy_s(name + 1, ARRAYSIZE(path) - (name + 1 - path), L"godot_runtime.dll")) {
		return 1;
	}

	// Keep the runtime loaded until process exit, including CRT teardown.
	HMODULE runtime = LoadLibraryExW(path, nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
	using Entry = int (*)();
	Entry entry = runtime ? reinterpret_cast<Entry>(GetProcAddress(runtime, "godot_player_main_v1")) : nullptr;
	if (!entry) {
		const wchar_t *message = runtime ? L"Incompatible godot_runtime.dll" : L"Cannot load godot_runtime.dll or its dependencies";
		if (GetFileType(GetStdHandle(STD_ERROR_HANDLE)) != FILE_TYPE_UNKNOWN) {
			fwprintf(stderr, L"%ls\n", message);
		} else {
			MessageBoxW(nullptr, message, L"Godot Player", MB_ICONERROR);
		}
		return 1;
	}
	return entry();
}
