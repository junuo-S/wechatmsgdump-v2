// wechat_keyhook.cpp —— 微信 4.x 密钥抓取最小 demo
//
// 设计要点（三件事）：
//   1. 在 AES_set_encrypt_key 入口打 inline hook（14 字节整块替换）
//   2. 每个调用把 32 字节参数拿来试解 page1
//   3. 抓到的第一把真 key 打印出来，然后【当场还原入口 + 自动卸载自己】
//
// ---------------------------------------------------------------------------
// 关于 EDX（重要，别删）
//
// 微信的 AES_set_decrypt_key（Weixin.dll+0x5B5AE70）是这么写的：
//
//     185b5ae74  call 0x185b5aee0        ; AES_set_encrypt_key
//     185b5ae79  shl  edx, 4             ; ← 把 EDX 当"轮数"用
//     185b5ae80  lea  rcx, [r8+rdx+0x10] ; 轮密钥数组尾部
//     185b5aeb.. aesimc 循环，从两端往中间换
//
// 而 AES_set_encrypt_key 内部确实会把 edx 设成轮数（128/192/256 → 9/11/13）。
// EDX 按 x64 ABI 是易失寄存器，可微信这段代码就是依赖这个"副作用返回值"。
// 只要 detour 在返回前碰一下 EDX，rdx 就变成天文数字，rcx 指到 key 缓冲区上方
// 几 KB，aesimc 循环会把调用者栈上 3~4KB 成对交换 —— 之后随便哪个 ret 弹到
// 换进来的垃圾就崩，而且崩的地方离 AES 十万八千里，极难查。
//
// 所以这里的 detour 不是"C 函数里转调 trampoline"，而是多一层手写机器码小桩：
//
//     入口 jmp → AesSetKeyStub（运行期生成，见 BuildStub）
//                   ├─ 保存 rcx / rdx / r8
//                   ├─ call OnAesSetKeyEnter   ← 全部 C 逻辑：校验、打印、还原入口
//                   ├─ 恢复 rcx / rdx / r8
//                   └─ jmp  g_trampoline        ← 尾跳，原函数直接 ret 回微信
//
// 尾跳意味着原函数跑完之后【我们没有任何收尾代码】：EAX 是它的返回值，
// EDX 是它留下的轮数，R8 是它留下的 key 指针，原样穿回微信调用者。
// 这比"push rdx / pop rdx"更强 —— 我们根本不进入返回路径。
//
// 桩的机器码（和反汇编一一对应，改一处要一起改）：
//
//   00: 48 83 EC 38                sub  rsp,38h
//   04: 48 89 4C 24 20             mov  [rsp+20h],rcx
//   09: 48 89 54 24 28             mov  [rsp+28h],rdx
//   0E: 4C 89 44 24 30             mov  [rsp+30h],r8
//   13: FF 15 1F 00 00 00          call qword ptr [rip+1Fh]   ; → +38h
//   19: 48 8B 4C 24 20             mov  rcx,[rsp+20h]
//   1E: 48 8B 54 24 28             mov  rdx,[rsp+28h]
//   23: 4C 8B 44 24 30             mov  r8, [rsp+30h]
//   28: 48 83 C4 38                add  rsp,38h
//   2C: FF 25 0E 00 00 00          jmp  qword ptr [rip+0Eh]   ; → +40h
//   32: CC ...                     int3 填充
//   38: <8 字节>                   OnAesSetKeyEnter
//   40: <8 字节>                   trampoline
//
// 栈：进入时 rsp 指向返回地址、rsp%16==8（和被 call 进来一样），
// sub rsp,38h 之后 rsp%16==0，[rsp, rsp+20h) 是给 call 的 shadow space，
// 0x20/0x28/0x30 三个槽存参数；add rsp,38h 之后栈恢复原样再尾跳。
//
// ---------------------------------------------------------------------------
// 自动卸载分两步，顺序不能反：
//   a) 抓到 key 的那次调用里，立刻把入口 14 字节还原 —— hook 从这一刻消失，
//      但这次调用本身还得走 trampoline 把原函数跑完（否则微信自己开不了库）
//   b) 等一会儿再 FreeLibraryAndExitThread —— 让可能还停在桩/Enter 里的
//      线程走完
//
// 为什么必须延迟 FreeLibrary：从 jmp 进来到 Enter 的 call，栈上有本 DLL 的
// 返回地址。直接 FreeLibrary 会把正在执行的代码页撤掉，进程当场崩。
//
// 编译：见 CMakeLists.txt / build.bat

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <cstring>

#pragma comment(lib, "bcrypt.lib")

// ---------------------------------------------------------------------------
// 配置
// ---------------------------------------------------------------------------

// 随便挑一个库，用来验证候选 key 对不对。
// 注意：必须是【当前登录账号】的库 —— 每个账号的 key 不同，拿旧账号的库来校验
// 会永远不命中，hook 就一直留着不卸。运行时在本机 xwechat_files 下找第一个带
// db_storage\contact\contact.db 的账号目录，不写死任何路径。
static char g_dbPath[MAX_PATH] = {};

// 微信 4.2.0.13 的 AES_set_encrypt_key（Weixin.dll 基址 + RVA）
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

static PFN_AES g_trampoline = nullptr; // 原 14 字节 + jmp 回 原函数+14
static BYTE*   g_stub       = nullptr; // detour 前哨桩（桩里会尾跳 g_trampoline）
static BYTE*   g_target     = nullptr; // 被 patch 的函数入口
static BYTE    g_saved[14];            // 安装前备份的原始字节
static HMODULE g_self       = nullptr;

// 0=还没抓到  1=已抓到，正在卸载
static volatile LONG g_state = 0;

// 0=入口还是 hook  1=入口已还原（保证只还原一次）
static volatile LONG g_unhooked = 0;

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
    do {
        if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
            continue;
        if (data.cFileName[0] == '.')
            continue;
        char candidate[MAX_PATH] = {};
        sprintf_s(candidate, sizeof(candidate), "%s\\%s\\db_storage\\contact\\contact.db",
                  root, data.cFileName);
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
    if (g_dbPath[0] == 0 && !ResolveProbeDatabase()) {
        Log("[ERR] xwechat_files 下找不到 contact.db\n");
        return;
    }
    HANDLE h = CreateFileA(g_dbPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        Log("[ERR] 打不开 contact.db，检查权限\n");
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
    if (!g_pageOk || key == nullptr) return false;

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
// 还原入口 / 卸载
// ---------------------------------------------------------------------------

// 立刻把入口 14 字节还原：从这一刻起微信里没有任何我们的跳转。
// 本次调用不受影响 —— 它已经拿着 trampoline 地址，会正常把原函数跑完。
static void RestoreEntry()
{
    if (InterlockedCompareExchange(&g_unhooked, 1, 0) != 0)
        return;

    DWORD old = 0;
    if (!VirtualProtect(g_target, 14, PAGE_EXECUTE_READWRITE, &old)) {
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
    // 入口在抓到 key 的那次调用里已经还原了，这里只负责把 DLL 自己卸掉。
    // 还要等一会儿：刚触发的那次调用所在线程可能还停在桩 / Enter 里，
    // 直接 FreeLibrary 会把正在执行的代码页撤掉。
    Sleep(500);

    // 用 FreeLibraryAndExitThread，不能用 FreeLibrary ——
    // 当前线程的代码就在这个 DLL 里，FreeLibrary 返回时会跳到已释放的内存。
    Log("[BYE] DLL 卸载\n");
    FreeLibraryAndExitThread(g_self, 0);
    return 0;
}

// ---------------------------------------------------------------------------
// hook 回调（由桩 call 进来，只做"副作用"，转发交给桩尾跳）
// ---------------------------------------------------------------------------

static void OnAesSetKeyEnter(const unsigned char* userKey, int bits, void* aesKey)
{
    (void)aesKey;

    // 快路径：一旦抓到，后面每次调用只多一次 compare，什么都不做
    if (g_state == 0 && bits == 256 && IsRealKey(userKey)) {
        // CAS 保证多线程下只有一个人负责打印、还原入口、卸载
        if (InterlockedCompareExchange(&g_state, 1, 0) == 0) {
            LogKey(userKey);

            // 1) 当场拆 hook：这件事必须在本次调用里做完，不能等线程
            RestoreEntry();

            // 2) 再安排一个延迟卸载，等还卡在本 DLL 里的线程走完
            HANDLE h = CreateThread(nullptr, 0, UninstallThread, nullptr, 0, nullptr);
            if (h) CloseHandle(h);
        }
    }
}

// ---------------------------------------------------------------------------
// 桩 / trampoline
// ---------------------------------------------------------------------------

// 生成 detour 前哨桩，机器码见文件顶部反汇编。写好之后只读可执行。
static BYTE* BuildStub()
{
    BYTE* p = (BYTE*)VirtualAlloc(nullptr, 0x100, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!p) return nullptr;

    static const BYTE code[] = {
        0x48, 0x83, 0xEC, 0x38,              // sub  rsp,38h
        0x48, 0x89, 0x4C, 0x24, 0x20,        // mov  [rsp+20h],rcx
        0x48, 0x89, 0x54, 0x24, 0x28,        // mov  [rsp+28h],rdx
        0x4C, 0x89, 0x44, 0x24, 0x30,        // mov  [rsp+30h],r8
        0xFF, 0x15, 0x1F, 0x00, 0x00, 0x00,  // call qword ptr [rip+1Fh]  → +38h
        0x48, 0x8B, 0x4C, 0x24, 0x20,        // mov  rcx,[rsp+20h]
        0x48, 0x8B, 0x54, 0x24, 0x28,        // mov  rdx,[rsp+28h]
        0x4C, 0x8B, 0x44, 0x24, 0x30,        // mov  r8, [rsp+30h]
        0x48, 0x83, 0xC4, 0x38,              // add  rsp,38h
        0xFF, 0x25, 0x0E, 0x00, 0x00, 0x00,  // jmp  qword ptr [rip+0Eh]  → +40h
    };

    memcpy(p, code, sizeof(code));
    memset(p + sizeof(code), 0xCC, 0x38 - sizeof(code));
    *(void**)(p + 0x38) = (void*)OnAesSetKeyEnter;
    *(void**)(p + 0x40) = (void*)g_trampoline;

    DWORD old = 0;
    if (!VirtualProtect(p, 0x100, PAGE_EXECUTE_READ, &old)) {
        VirtualFree(p, 0, MEM_RELEASE);
        return nullptr;
    }
    FlushInstructionCache(GetCurrentProcess(), p, 0x100);
    return p;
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
    // 这块内存是进程级的 VirtualAlloc，DLL 卸载后依然有效（也就不回收了）
    BYTE* tramp = (BYTE*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE,
                                      PAGE_EXECUTE_READWRITE);
    if (!tramp) return false;
    memcpy(tramp, g_target, 14);
    tramp[14] = 0xFF;
    tramp[15] = 0x25;
    *(DWORD*)(tramp + 16) = 0;
    *(void**)(tramp + 20) = g_target + 14;
    g_trampoline = (PFN_AES)tramp;

    // 桩里要写死 trampoline 地址，所以必须在上一步之后
    g_stub = BuildStub();
    if (!g_stub) return false;

    // 入口改成 FF 25 [rip+0] + 8 字节绝对地址，正好 14 字节
    DWORD old = 0;
    if (!VirtualProtect(g_target, 14, PAGE_EXECUTE_READWRITE, &old)) return false;

    BYTE patch[14] = { 0xFF, 0x25, 0, 0, 0, 0 };
    *(void**)(patch + 6) = (void*)g_stub;
    memcpy(g_target, patch, 14);

    VirtualProtect(g_target, 14, old, &old);
    FlushInstructionCache(GetCurrentProcess(), g_target, 14);

    Log("[OK] hook 已安装（桩尾跳 + C 侧只做校验）\n");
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
