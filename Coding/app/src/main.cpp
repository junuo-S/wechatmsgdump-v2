#include <windows.h>
#include <shellapi.h>

#include <string>
#include <vector>

static std::string toUtf8(const wchar_t *text)
{
	const int length = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
	if (length <= 1)
		return std::string();
	std::string result(static_cast<std::size_t>(length), '\0');
	WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), length, nullptr, nullptr);
	result.resize(static_cast<std::size_t>(length - 1));
	return result;
}

static std::wstring ownDirectory()
{
	const DWORD capacity = static_cast<DWORD>(MAX_PATH * 4);
	std::wstring path(capacity, L'\0');
	const DWORD length = GetModuleFileNameW(nullptr, path.data(), capacity);
	if (length == 0 || length >= capacity)
		return std::wstring();
	path.resize(static_cast<std::size_t>(length));
	const std::size_t separator = path.find_last_of(L"\\/");
	if (separator == std::wstring::npos)
		return std::wstring();
	path.resize(separator + 1);
	return path;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
	int argumentCount = 0;
	LPWSTR *wideArguments = CommandLineToArgvW(GetCommandLineW(), &argumentCount);
	if (!wideArguments)
		return 1;
	std::vector<std::string> arguments;
	arguments.reserve(static_cast<std::size_t>(argumentCount));
	for (int i = 0; i < argumentCount; ++i)
	{
		arguments.push_back(toUtf8(wideArguments[i]));
	}
	LocalFree(wideArguments);
	std::vector<char *> rawArguments;
	rawArguments.reserve(arguments.size());
	for (std::string &argument : arguments)
	{
		rawArguments.push_back(argument.data());
	}
	if (!SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS))
		return 2;
	const std::wstring directory = ownDirectory();
	if (directory.empty())
		return 2;
	const std::wstring libraryPath = directory + L"msgui.dll";
	HMODULE module = LoadLibraryExW(libraryPath.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
	if (!module)
		return 2;
	using MsgMainExec = int (*)(int, char **);
	auto entry = reinterpret_cast<MsgMainExec>(GetProcAddress(module, "MsgMainExec"));
	if (!entry)
	{
		FreeLibrary(module);
		return 3;
	}
	const int result = entry(static_cast<int>(rawArguments.size()), rawArguments.data());
	return result;
}