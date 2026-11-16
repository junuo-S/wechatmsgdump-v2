// wechat_keyhook.cpp —— 微信 4.x 密钥抓取最小 demo
//
// 设计要点（三件事）：
//   1. 在 AES_set_encrypt_key 入口打 inline hook（14 字节整块替换）
//   2. 每个调用把 32 字节参数拿来试解 page1
//   3. 抓到的第一把真 key 打印出来，然后【自动卸载自己】
//
// 自动卸载分两步，顺序不能反：
//   a) 先把入口那 14 字节还原 —— hook 立刻消失，微信恢复原样，不再有任何跳转开销
//   b) 等一会儿，再 FreeLibraryAndExitThread —— 让可能还在本 DLL 里的线程走完
//
// 为什么必须延迟：从 jmp 进来到 return 出去，栈上有本 DLL 的返回地址。
// 直接 FreeLibrary 会把正在执行的代码页撤掉，进程当场崩。
//
// 编译：见 CMakeLists.txt / build.bat

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>

#pragma comment(lib, "bcrypt.lib")

// ---------------------------------------------------------------------------
// 配置
// ---------------------------------------------------------------------------

// 随便挑一个库，用来验证候选 key 对不对
static const char* DB_PATH =
    "C:\\Users\\junuo\\Documents\\xwechat_files\\"
    "wxid_5v4gh7iwijmi22_44f9\\db_storage\\contact\\contact.db";

// 微信 4.2.0.12 的 AES_set_encrypt_key（Weixin.dll 基址 + RVA）
static const UINT64 AES_RVA = 0x5B5AEE0;

// 函数入口 14 字节：sub rsp,8 / mov rax,-1 / test rcx,rcx
static const BYTE kPrologue[14] = {
    0x48, 0x83, 0xEC, 0x08,
    0x48, 0xC7, 0xC0, 0xFF, 0xFF, 0xFF, 0xFF,
    0x48, 0x85, 0xC9
};

// SQLCipher 解对 page1 后，明文开头必然是这 8 字节（2^-64 误判率）
static const BYTE kPageMagic[8] = { 0x10, 0x00, 0x02, 0x02, 0x50, 0x40, 0x20, 0x20 };

static const int PAGE_SZ = 4096;

typedef int (__cdecl *PFN_AES)(const unsigned char*, int, void*);

// ---------------------------------------------------------------------------
// 全局状态
// ---------------------------------------------------------------------------

static PFN_AES g_orig   = nullptr;   // trampoline：原 14 字节 + 跳回原位
static BYTE*   g_target = nullptr;   // 被 patch 的函数入口
static BYTE    g_saved[14];          // 安装前备份的原始字节
static HMODULE g_self   = nullptr;

// 0=还没抓到  1=已抓到，正在卸载
static volatile LONG g_state = 0;

static BYTE g_page[PAGE_SZ];
static bool g_pageOk = false;

// ---------------------------------------------------------------------------
// 工具
// ---------------------------------------------------------------------------

static void Log(const char* s) { OutputDebugStringA(s); }

static void LogKey(const unsigned char* key)
{
    char hex[80];
    for (int i = 0; i < 32; i++)
        sprintf_s(hex + i * 2, 3, "%02x", key[i]);
    hex[64] = 0;

    Log("[HIT] ");
    Log(hex);
    Log("\n");
}

// 只读 page1 一次，省得 hook 里反复读盘
static void LoadPage()
{
    HANDLE h = CreateFileA(DB_PATH, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        Log("[ERR] 打不开 DB_PATH，检查路径\n");
        return;
    }
    DWORD rd = 0;
    g_pageOk = ReadFile(h, g_page, PAGE_SZ, &rd, nullptr) && rd == PAGE_SZ;
    CloseHandle(h);
    if (!g_pageOk) Log("[ERR] page1 读取不足 4096 字节\n");
}

// 拿候选 key 解 page1 前 16 字节，比对 8 字节固定头
static bool IsRealKey(const unsigned char* key)
{
    if (!g_pageOk) return false;

    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_KEY_HANDLE hKey = nullptr;
    bool ok = false;

    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_AES_ALGORITHM, nullptr, 0) < 0)
        return false;

    do {
        if (BCryptSetProperty(hAlg, BCRYPT_CHAINING_MODE,
                              (PUCHAR)BCRYPT_CHAIN_MODE_CBC,
                              sizeof(BCRYPT_CHAIN_MODE_CBC), 0) < 0) break;

        if (BCryptGenerateSymmetricKey(hAlg, &hKey, nullptr, 0,
                                       (PUCHAR)key, 32, 0) < 0) break;

        // page1 布局：file[16:4016] 是密文，file[4016:4032] 是 IV
        BYTE iv[16];
        memcpy(iv, g_page + PAGE_SZ - 80, 16);

        BYTE out[16];
        ULONG n = 0;
        if (BCryptDecrypt(hKey, g_page + 16, 16, nullptr, iv, 16,
                          out, 16, &n, 0) < 0) break;

        ok = (n == 16 && memcmp(out, kPageMagic, 8) == 0);
    } while (0);

    if (hKey) BCryptDestroyKey(hKey);
    if (hAlg) BCryptCloseAlgorithmProvider(hAlg, 0);
    return ok;
}

// ---------------------------------------------------------------------------
// 卸载
// ---------------------------------------------------------------------------

static DWORD WINAPI UninstallThread(LPVOID)
{
    // 1) 等发起卸载的那次调用返回
    Sleep(300);

    // 2) 还原入口 14 字节 —— 从这一刻起微信里没有任何我们的跳转
    DWORD old = 0;
    if (VirtualProtect(g_target, 14, PAGE_EXECUTE_READWRITE, &old)) {
        memcpy(g_target, g_saved, 14);
        VirtualProtect(g_target, 14, old, &old);
        FlushInstructionCache(GetCurrentProcess(), g_target, 14);
        Log("[UNHOOK] 入口已还原，hook 消失\n");
    } else {
        Log("[WARN] VirtualProtect 失败，hook 还在\n");
    }

    // 3) 再等一会儿，让极少数刚好卡在 OnAesSetKey 里的线程走完
    Sleep(300);

    // 4) 卸载自己。必须用 FreeLibraryAndExitThread，不能用 FreeLibrary——
    //    当前线程的代码就在这个 DLL 里，FreeLibrary 返回时会跳到已释放的内存。
    Log("[BYE] DLL 卸载\n");
    FreeLibraryAndExitThread(g_self, 0);
    return 0;
}

// ---------------------------------------------------------------------------
// hook 回调
// ---------------------------------------------------------------------------

static int __cdecl OnAesSetKey(const unsigned char* userKey, int bits, void* aesKey)
{
    // 快路径：一旦抓到，后面每次调用只多一次 compare，什么都不做
    if (g_state == 0 && bits == 256 && IsRealKey(userKey)) {
        // CAS 保证多线程下只有一个人负责打印和卸载
        if (InterlockedCompareExchange(&g_state, 1, 0) == 0) {
            LogKey(userKey);
            HANDLE h = CreateThread(nullptr, 0, UninstallThread, nullptr, 0, nullptr);
            if (h) CloseHandle(h);
        }
    }

    // 无论如何都要把活干完，否则微信自己开不了库
    return g_orig(userKey, bits, aesKey);
}

// ---------------------------------------------------------------------------
// 安装
// ---------------------------------------------------------------------------

static bool InstallHook()
{
    HMODULE hWeixin = GetModuleHandleA("Weixin.dll");
    if (!hWeixin) {
        Log("[ERR] Weixin.dll 未加载\n");
        return false;
    }

    g_target = (BYTE*)((BYTE*)hWeixin + AES_RVA);

    if (memcmp(g_target, kPrologue, 14) != 0) {
        Log("[ERR] 序言不匹配，版本对不上\n");
        return false;
    }
    memcpy(g_saved, g_target, 14);

    // trampoline：原 14 字节 + jmp 回 原函数+14
    BYTE* tramp = (BYTE*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE,
                                      PAGE_EXECUTE_READWRITE);
    if (!tramp) return false;
    memcpy(tramp, g_target, 14);
    tramp[14] = 0xFF;
    tramp[15] = 0x25;
    *(DWORD*)(tramp + 16) = 0;
    *(void**)(tramp + 20) = g_target + 14;
    g_orig = (PFN_AES)tramp;

    // 入口改成 FF 25 [rip+0] + 8 字节绝对地址，正好 14 字节
    DWORD old = 0;
    if (!VirtualProtect(g_target, 14, PAGE_EXECUTE_READWRITE, &old)) return false;

    BYTE patch[14] = { 0xFF, 0x25, 0, 0, 0, 0 };
    *(void**)(patch + 6) = (void*)OnAesSetKey;
    memcpy(g_target, patch, 14);

    VirtualProtect(g_target, 14, old, &old);
    FlushInstructionCache(GetCurrentProcess(), g_target, 14);

    Log("[OK] hook 已安装\n");
    return true;
}

// ---------------------------------------------------------------------------
// 入口
// ---------------------------------------------------------------------------

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID)
{
    if (reason == DLL_PROCESS_ATTACH) {
        g_self = hModule;
        DisableThreadLibraryCalls(hModule);
        LoadPage();
        InstallHook();
    }
    return TRUE;
}
