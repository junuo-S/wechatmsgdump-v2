#include <windows.h>

static int RunSmoke(int argc, char **argv)
{
	HMODULE module = LoadLibraryExW(L"msgui.dll", nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
	if (module == nullptr)
		return 1;
	using Entry = int (*)(int, char **);
	Entry entry = reinterpret_cast<Entry>(GetProcAddress(module, "MsgMainExec"));
	if (entry == nullptr)
		return 2;
	return entry(argc, argv);
}

int main(int argc, char **argv)
{
	return RunSmoke(argc, argv);
}
