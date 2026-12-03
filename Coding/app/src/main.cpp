#include <windows.h>
#include <shellapi.h>

#include <string>
#include <vector>

#include "junuobase/core.h"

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
		arguments.push_back(junuo::base::text::WideToUtf8(wideArguments[i]));
	}
	LocalFree(wideArguments);
	std::vector<char *> rawArguments;
	rawArguments.reserve(arguments.size());
	for (std::string &argument : arguments)
	{
		rawArguments.push_back(argument.data());
	}
	const std::wstring directory = junuo::base::process::ExecutableDirectory();
	if (directory.empty())
		return 2;
	const std::wstring libraryPath = directory + L"\\msgui.dll";
	HMODULE module = LoadLibraryExW(libraryPath.c_str(), nullptr, 0);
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
