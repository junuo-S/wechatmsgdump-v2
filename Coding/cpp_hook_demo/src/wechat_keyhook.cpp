#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <cstring>

#pragma comment(lib, "bcrypt.lib")

static char g_dbPath[MAX_PATH] = {};
static const UINT64 AES_RVA = 0x5B5AEE0;
static const BYTE kPrologue[14] = {
	0x48, 0x83, 0xEC, 0x08,
	0x48, 0xC7, 0xC0, 0xFF, 0xFF, 0xFF, 0xFF,
	0x48, 0x85, 0xC9
};
static const BYTE kPageMagic[8] = { 0x10, 0x00, 0x02, 0x02, 0x50, 0x40, 0x20, 0x20 };
static const int PAGE_SZ = 4096;

typedef int (__cdecl *PFN_AES)(const unsigned char*, int, void*);

static PFN_AES g_trampoline = nullptr;
static BYTE *g_stub = nullptr;
static BYTE *g_target = nullptr;
static BYTE g_saved[14];
static HMODULE g_self = nullptr;
static volatile LONG g_state = 0;
static volatile LONG g_unhooked = 0;
static BYTE g_page[PAGE_SZ];
static bool g_pageOk = false;

static void Log(const char *s) { OutputDebugStringA(s); }

static void LogKey(const unsigned char *key)
{
	char hex[80];
	for (int i = 0; i < 32; i++)
		sprintf_s(hex + i * 2, 3, "%02x", key[i]);
	hex[64] = 0;
	Log("[HIT] ");
	Log(hex);
	Log("\n");
}

static bool ResolveProbeDatabase()
{
	char profile[MAX_PATH] = {};
	if (GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH) == 0)
		return false;
	char root[MAX_PATH] = {};
	sprintf_s(root, sizeof(root), "%s\\Documents\\xwechat_files", profile);
	char pattern[MAX_PATH] = {};
	sprintf_s(pattern, sizeof(pattern), "%s\\*", root);
	WIN32_FIND_DATAA data = {};
	HANDLE find = FindFirstFileA(pattern, &data);
	if (find == INVALID_HANDLE_VALUE)
		return false;
	bool found = false;
	do
	{
		if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
			continue;
		if (data.cFileName[0] == '.')
			continue;
		char candidate[MAX_PATH] = {};
		sprintf_s(candidate, sizeof(candidate), "%s\\%s\\db_storage\\contact\\contact.db", root, data.cFileName);
		if (GetFileAttributesA(candidate) == INVALID_FILE_ATTRIBUTES)
			continue;
		strcpy_s(g_dbPath, sizeof(g_dbPath), candidate);
		found = true;
		break;
	} while (FindNextFileA(find, &data));
	FindClose(find);
	return found;
}

static void LoadPage()
{
	if (g_dbPath[0] == 0 && !ResolveProbeDatabase())
	{
		Log("[ERR] xwechat_files 下找不到 contact.db\n");
		return;
	}
	HANDLE h = CreateFileA(g_dbPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
	if (h == INVALID_HANDLE_VALUE)
	{
		Log("[ERR] 打不开 contact.db，检查权限\n");
		return;
	}
	DWORD rd = 0;
	g_pageOk = ReadFile(h, g_page, PAGE_SZ, &rd, nullptr) && rd == PAGE_SZ;
	CloseHandle(h);
	if (!g_pageOk)
		Log("[ERR] page1 读取不足 4096 字节\n");
}

static bool IsRealKey(const unsigned char *key)
{
	if (!g_pageOk || key == nullptr)
		return false;
	BCRYPT_ALG_HANDLE hAlg = nullptr;
	BCRYPT_KEY_HANDLE hKey = nullptr;
	bool ok = false;
	if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_AES_ALGORITHM, nullptr, 0) < 0)
		return false;
	do
	{
		if (BCryptSetProperty(hAlg, BCRYPT_CHAINING_MODE, (PUCHAR)BCRYPT_CHAIN_MODE_CBC, sizeof(BCRYPT_CHAIN_MODE_CBC), 0) < 0)
			break;
		if (BCryptGenerateSymmetricKey(hAlg, &hKey, nullptr, 0, (PUCHAR)key, 32, 0) < 0)
			break;
		BYTE iv[16];
		memcpy(iv, g_page + PAGE_SZ - 80, 16);
		BYTE out[16];
		ULONG n = 0;
		if (BCryptDecrypt(hKey, g_page + 16, 16, nullptr, iv, 16, out, 16, &n, 0) < 0)
			break;
		ok = (n == 16 && memcmp(out, kPageMagic, 8) == 0);
	} while (0);
	if (hKey)
		BCryptDestroyKey(hKey);
	if (hAlg)
		BCryptCloseAlgorithmProvider(hAlg, 0);
	return ok;
}

static void RestoreEntry()
{
	if (InterlockedCompareExchange(&g_unhooked, 1, 0) != 0)
		return;
	DWORD old = 0;
	if (!VirtualProtect(g_target, 14, PAGE_EXECUTE_READWRITE, &old))
	{
		Log("[WARN] VirtualProtect 失败，hook 还在\n");
		return;
	}
	memcpy(g_target, g_saved, 14);
	VirtualProtect(g_target, 14, old, &old);
	FlushInstructionCache(GetCurrentProcess(), g_target, 14);
	Log("[UNHOOK] 入口已还原，hook 立刻消失\n");
}

static DWORD WINAPI UninstallThread(LPVOID)
{
	Sleep(500);
	Log("[BYE] DLL 卸载\n");
	FreeLibraryAndExitThread(g_self, 0);
	return 0;
}

static void OnAesSetKeyEnter(const unsigned char *userKey, int bits, void *aesKey)
{
	(void)aesKey;
	if (g_state == 0 && bits == 256 && IsRealKey(userKey))
	{
		if (InterlockedCompareExchange(&g_state, 1, 0) == 0)
		{
			LogKey(userKey);
			RestoreEntry();
			HANDLE h = CreateThread(nullptr, 0, UninstallThread, nullptr, 0, nullptr);
			if (h)
				CloseHandle(h);
		}
	}
}

static BYTE *BuildStub()
{
	BYTE *p = (BYTE *)VirtualAlloc(nullptr, 0x100, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (!p)
		return nullptr;
	static const BYTE code[] = {
		0x48, 0x83, 0xEC, 0x38,
		0x48, 0x89, 0x4C, 0x24, 0x20,
		0x48, 0x89, 0x54, 0x24, 0x28,
		0x4C, 0x89, 0x44, 0x24, 0x30,
		0xFF, 0x15, 0x1F, 0x00, 0x00, 0x00,
		0x48, 0x8B, 0x4C, 0x24, 0x20,
		0x48, 0x8B, 0x54, 0x24, 0x28,
		0x4C, 0x8B, 0x44, 0x24, 0x30,
		0x48, 0x83, 0xC4, 0x38,
		0xFF, 0x25, 0x0E, 0x00, 0x00, 0x00,
	};
	memcpy(p, code, sizeof(code));
	memset(p + sizeof(code), 0xCC, 0x38 - sizeof(code));
	*(void **)(p + 0x38) = (void *)OnAesSetKeyEnter;
	*(void **)(p + 0x40) = (void *)g_trampoline;
	DWORD old = 0;
	if (!VirtualProtect(p, 0x100, PAGE_EXECUTE_READ, &old))
	{
		VirtualFree(p, 0, MEM_RELEASE);
		return nullptr;
	}
	FlushInstructionCache(GetCurrentProcess(), p, 0x100);
	return p;
}

static bool InstallHook()
{
	HMODULE hWeixin = GetModuleHandleA("Weixin.dll");
	if (!hWeixin)
	{
		Log("[ERR] Weixin.dll 未加载\n");
		return false;
	}
	g_target = (BYTE *)((BYTE *)hWeixin + AES_RVA);
	if (memcmp(g_target, kPrologue, 14) != 0)
	{
		Log("[ERR] 序言不匹配，版本对不上\n");
		return false;
	}
	memcpy(g_saved, g_target, 14);
	BYTE *tramp = (BYTE *)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
	if (!tramp)
		return false;
	memcpy(tramp, g_target, 14);
	tramp[14] = 0xFF;
	tramp[15] = 0x25;
	*(DWORD *)(tramp + 16) = 0;
	*(void **)(tramp + 20) = g_target + 14;
	g_trampoline = (PFN_AES)tramp;
	g_stub = BuildStub();
	if (!g_stub)
		return false;
	DWORD old = 0;
	if (!VirtualProtect(g_target, 14, PAGE_EXECUTE_READWRITE, &old))
		return false;
	BYTE patch[14] = { 0xFF, 0x25, 0, 0, 0, 0 };
	*(void **)(patch + 6) = (void *)g_stub;
	memcpy(g_target, patch, 14);
	VirtualProtect(g_target, 14, old, &old);
	FlushInstructionCache(GetCurrentProcess(), g_target, 14);
	Log("[OK] hook 已安装（桩尾跳 + C 侧只做校验）\n");
	return true;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
	if (reason == DLL_PROCESS_ATTACH)
	{
		g_self = hModule;
		DisableThreadLibraryCalls(hModule);
		LoadPage();
		InstallHook();
	}
	return TRUE;
}
