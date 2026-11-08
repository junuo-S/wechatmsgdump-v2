#include "module_info.h"

#include <psapi.h>
#include <winver.h>

#pragma comment(lib, "Version.lib")
#pragma comment(lib, "Psapi.lib")

#include <vector>

HMODULE FindModuleByName(const wchar_t *moduleName)
{
	HMODULE modules[1024]{};
	DWORD needed = 0;
	if (!EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &needed))
		return nullptr;
	for (DWORD index = 0; index < needed / sizeof(HMODULE); ++index)
	{
		wchar_t baseName[MAX_PATH]{};
		if (GetModuleBaseNameW(GetCurrentProcess(), modules[index], baseName, MAX_PATH) && _wcsicmp(baseName, moduleName) == 0)
			return modules[index];
	}
	return nullptr;
}

std::wstring QueryModuleVersion(HMODULE module)
{
	wchar_t path[MAX_PATH]{};
	if (!GetModuleFileNameW(module, path, MAX_PATH))
		return std::wstring();
	DWORD ignored = 0;
	const DWORD size = GetFileVersionInfoSizeW(path, &ignored);
	if (size == 0)
		return std::wstring();
	std::vector<BYTE> data(size);
	if (!GetFileVersionInfoW(path, 0, size, data.data()))
		return std::wstring();
	VS_FIXEDFILEINFO *info = nullptr;
	UINT length = 0;
	if (!VerQueryValueW(data.data(), L"\\", reinterpret_cast<LPVOID *>(&info), &length) || !info)
		return std::wstring();
	const DWORD major = HIWORD(info->dwFileVersionMS);
	const DWORD minor = LOWORD(info->dwFileVersionMS);
	const DWORD build = HIWORD(info->dwFileVersionLS);
	return std::to_wstring(major) + L"." + std::to_wstring(minor) + L"." + std::to_wstring(build);
}
