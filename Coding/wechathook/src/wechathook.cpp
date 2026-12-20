#include <windows.h>

#include "hookservice.h"

static DWORD WINAPI ServiceThread(void *context)
{
	JHookService service(static_cast<HMODULE>(context));
	service.run();
	return 0;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(module);
		const HANDLE thread = CreateThread(nullptr, 0, ServiceThread, static_cast<LPVOID>(module), 0, nullptr);
		if (thread != nullptr)
			CloseHandle(thread);
	}
	return TRUE;
}
