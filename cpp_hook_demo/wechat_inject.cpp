// wechat_inject.cpp —— 把 wechat_keyhook.dll 注入到指定进程（20 行核心逻辑）
//
// 编译：cl /O2 /EHsc wechat_inject.cpp
// 用法：wechat_inject.exe <微信主进程PID> <wechat_keyhook.dll 的绝对路径>
//
// 注入原理：RemoteThread 让目标进程自己调 LoadLibraryW。
//   1. OpenProcess 拿到句柄
//   2. VirtualAllocEx + WriteProcessMemory 把 DLL 路径字符串写进目标进程
//   3. CreateRemoteThread 的入口设成 LoadLibraryW，参数就是那个路径
//   4. 目标进程加载 DLL → DllMain 执行 → hook 装上

#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cwchar>

int wmain(int argc, wchar_t** argv)
{
    if (argc < 3) {
        printf("usage: wechat_inject.exe <PID> <dll_path>\n");
        return 1;
    }

    DWORD pid = (DWORD)wcstoul(argv[1], nullptr, 10);
    printf("target pid = %lu\n", pid);
    wchar_t full[MAX_PATH];
    if (!_wfullpath(full, argv[2], MAX_PATH)) {
        printf("bad dll path\n");
        return 1;
    }
    if (GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) {
        printf("dll not found\n");
        return 1;
    }

    HANDLE h = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
        PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
        FALSE, pid);
    if (!h) {
        printf("OpenProcess failed, err=%lu\n", GetLastError());
        return 1;
    }

    SIZE_T sz = (wcslen(full) + 1) * sizeof(wchar_t);
    void* mem = VirtualAllocEx(h, nullptr, sz, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!mem) { printf("VirtualAllocEx failed, err=%lu\n", GetLastError()); CloseHandle(h); return 1; }
    if (!WriteProcessMemory(h, mem, full, sz, nullptr))
        printf("WriteProcessMemory failed, err=%lu\n", GetLastError());

    LPTHREAD_START_ROUTINE pLoad =
        (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");

    HANDLE t = CreateRemoteThread(h, nullptr, 0, pLoad, mem, 0, nullptr);
    if (!t) { printf("CreateRemoteThread failed, err=%lu\n", GetLastError()); CloseHandle(h); return 1; }

    WaitForSingleObject(t, 10000);
    DWORD modBase = 0;
    GetExitCodeThread(t, &modBase);
    printf("LoadLibraryW -> 0x%08lX %s\n", modBase,
           modBase ? "(dll loaded)" : "(load failed)");

    CloseHandle(t);
    VirtualFreeEx(h, mem, 0, MEM_RELEASE);
    CloseHandle(h);
    return modBase ? 0 : 1;
}
