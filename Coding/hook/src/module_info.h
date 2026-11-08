#pragma once

#include <windows.h>

#include <string>

HMODULE FindModuleByName(const wchar_t *moduleName);
std::wstring QueryModuleVersion(HMODULE module);
