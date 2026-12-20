# cpp_hook_demo

微信 4.x 密钥抓取的最小 inline hook 示例。本目录属于 `Coding` 主构建的一部分，由
`Coding/CMakeLists.txt` 通过 `add_subdirectory(cpp_hook_demo)` 引入，构建定义使用
`Coding/cmake/junuo.cmake` 的 `junuo_*` 接口。产物输出到主构建的 `output/bin` 下，
不再单独配置 `build-demo`。

这是用于讲解 hook 思路的演示工程；产品内使用的正式实现见 `Coding/wechathook`。

## 目标

| 目标 | 类型 | 说明 |
| --- | --- | --- |
| `wechat_keyhook` | SHARED | 注入目标进程后，在 `AES_set_encrypt_key` 入口打 inline hook，用每个候选 key 试解 page1，抓到真 key 后打印、还原入口并自动卸载自己 |
| `wechat_inject` | CONSOLE | 用法：`wechat_inject.exe <PID> <wechat_keyhook.dll 路径>`，通过 RemoteThread + LoadLibraryW 注入 DLL |

## 构建与运行

```powershell
cmake -S Coding --preset debug
cmake --build --preset debug --parallel
build-debug\output\bin\wechat_inject.exe <微信主进程PID> build-debug\output\bin\wechat_keyhook.dll
```

抓到的 key 通过 `OutputDebugStringA` 输出，可用 DebugView、WinDbg 或 Visual Studio
输出窗口查看。

## 设计要点

1. 在 `AES_set_encrypt_key` 入口打 inline hook（14 字节整块替换）。
2. 每次调用把 32 字节参数拿来试解 page1。
3. 抓到的第一把真 key 打印出来，然后当场还原入口并自动卸载自己。

运行时在本机 `%USERPROFILE%\Documents\xwechat_files` 下寻找第一个含
`db_storage\contact\contact.db` 的账号目录作为探针库，不写死任何路径。
微信 4.2.0.13 的 `AES_set_encrypt_key` 位于 `Weixin.dll` 基址加 `0x5B5AEE0`，
入口前 14 字节为 `sub rsp,8` / `mov rax,-1` / `test rcx,rcx`，安装前会逐字节比对。
page1 布局：`file[16:4016]` 是密文，`file[4016:4032]` 是 IV；用候选 key 做
AES-256-CBC 解密前 16 字节，明文开头与固定 8 字节页头比对（误判率 2^-64）。

## 关于 EDX

微信的 `AES_set_decrypt_key`（`Weixin.dll+0x5B5AE70`）在调用 `AES_set_encrypt_key`
之后，会把 EDX 当作“轮数”使用：

```text
185b5ae74  call 0x185b5aee0
185b5ae79  shl  edx, 4
185b5ae80  lea  rcx, [r8+rdx+0x10]
185b5aeb.. aesimc ...
```

`AES_set_encrypt_key` 内部会把 EDX 设为轮数（128/192/256 → 9/11/13）。EDX 按 x64 ABI
是易失寄存器，但这里调用方依赖它留下的这个“副作用返回值”。只要 detour 在返回前
碰了 EDX，RDX 就会变成错误的值，RCX 指到 key 缓冲区上方，随后 aesimc 循环会成对
交换调用者栈上数据，导致调用方在别处崩溃，极难排查。

所以 detour 不是“C 函数里转调 trampoline”，而是多一层手写机器码桩：

```text
入口 jmp -> 桩（运行期生成）
              保存 rcx / rdx / r8
              call OnAesSetKeyEnter    全部 C 逻辑：校验、打印、还原入口
              恢复 rcx / rdx / r8
              jmp trampoline           尾跳到原函数，直接 ret 回微信
```

尾跳意味着原函数跑完后没有额外收尾代码：EAX 是原函数返回值，EDX 是它留下的轮数，
R8 是它留下的 key 指针，都会原样穿回微信调用者。

桩的机器码（与源码中的字节数组一一对应，改一处要一起改）：

```text
00: 48 83 EC 38                sub  rsp,38h
04: 48 89 4C 24 20             mov  [rsp+20h],rcx
09: 48 89 54 24 28             mov  [rsp+28h],rdx
0E: 4C 89 44 24 30             mov  [rsp+30h],r8
13: FF 15 1F 00 00 00          call qword ptr [rip+1Fh]   -> +38h
19: 48 8B 4C 24 20             mov  rcx,[rsp+20h]
1E: 48 8B 54 24 28             mov  rdx,[rsp+28h]
23: 4C 8B 44 24 30             mov  r8, [rsp+30h]
28: 48 83 C4 38                add  rsp,38h
2C: FF 25 0E 00 00 00          jmp  qword ptr [rip+0Eh]   -> +40h
32: CC ...                     int3 填充
38: <8 字节>                   OnAesSetKeyEnter
40: <8 字节>                   trampoline
```

栈：进入时 rsp 指向返回地址、rsp%16==8，sub rsp,38h 后 rsp%16==0，
`[rsp, rsp+20h)` 是给 call 的 shadow space，`0x20/0x28/0x30` 三个槽存参数；
add rsp,38h 后栈恢复原样再尾跳。

## 自动卸载

顺序不能反：

1. 抓到 key 的那次调用里，立刻把入口 14 字节还原，hook 从此消失。本次调用仍会走
   trampoline 把原函数跑完。
2. 等一会儿再 `FreeLibraryAndExitThread`，让可能还停在桩 / 回调里的线程走完。

必须延迟卸载：从 jmp 进来直到 Enter 返回，栈上还有指向本 DLL 的返回地址，直接
FreeLibrary 会撤回正在执行的代码页。卸载线程必须用 `FreeLibraryAndExitThread`，
不能用 `FreeLibrary`，否则当前线程在调用返回时会跳到已释放的内存。

## 实现说明

- 入口 14 字节替换为 `FF 25 00 00 00 00` + 桩地址的 8 字节绝对跳转。
- trampoline 为原 14 字节 + `FF 25` 绝对跳转回 `原入口+14`。
- 探针库只在安装前读取一次 page1，hook 内不读盘。
- `g_state` 和 `g_unhooked` 使用 InterlockedCompareExchange，保证多线程下只有一个线程
  负责打印、还原与卸载。
- 本演示直接按固定 RVA / 序言工作；版本变化时需同步更新。
