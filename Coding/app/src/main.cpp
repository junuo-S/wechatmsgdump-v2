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
	HMODULE module = LoadLibraryW(L"msgui.dll");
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
	FreeLibrary(module);
	return result;
}
