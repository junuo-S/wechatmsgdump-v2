#include <windows.h>

#include <cstdint>

#include "hook_engine.h"
#include "key_sink.h"
#include "locator.h"
#include "module_info.h"
#include "profiles.h"

static constexpr wchar_t gs_pipeName[] = L"\\\\.\\pipe\\wechatmsgdump_hook";

using AesSetEncryptKey = int (*)(const unsigned char *, int, void *);

static JKeySink g_keySink;
static JHookEngine g_hookEngine;
static AesSetEncryptKey g_originalAesSetEncryptKey = nullptr;

static int HookAesSetEncryptKey(const unsigned char *userKey, int bits, void *key)
{
	if (userKey && bits == 256)
		g_keySink.send(userKey, 32);
	return g_originalAesSetEncryptKey(userKey, bits, key);
}

static DWORD WINAPI CaptureThread(void *)
{
	if (!g_keySink.connect(gs_pipeName, 50))
		return 0;
	HMODULE module = FindModuleByName(L"Weixin.dll");
	if (!module)
		return 0;
	const std::wstring version = QueryModuleVersion(module);
	const CaptureProfile *profile = FindCaptureProfile(version);
	HookSpec spec{HookLocatorKind::Export, "AES_set_encrypt_key", nullptr, 0};
	if (profile)
		spec = profile->hook;
	void *target = LocateHook(module, spec);
	if (!target && spec.kind != HookLocatorKind::Export)
	{
		HookSpec exportSpec{HookLocatorKind::Export, "AES_set_encrypt_key", nullptr, 0};
		target = LocateHook(module, exportSpec);
	}
	if (!target)
		return 0;
	g_hookEngine.install(target, reinterpret_cast<void *>(&HookAesSetEncryptKey), reinterpret_cast<void **>(&g_originalAesSetEncryptKey));
	return 0;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		DisableThreadLibraryCalls(module);
		CreateThread(nullptr, 0, CaptureThread, nullptr, 0, nullptr);
	}
	else if (reason == DLL_PROCESS_DETACH)
	{
		g_hookEngine.uninstall();
		g_keySink.close();
	}
	return TRUE;
}

