# =============================================================================
# cpp_hook_demo —— 微信 4.x 密钥抓取 hook 示例
#
# 两个独立工程（在 Visual Studio 里就是同一个解决方案下的两个项目）：
#
#   wechat_keyhook  SHARED 库  →  wechat_keyhook.dll
#       注入目标进程后，DllMain 里对 AES_set_encrypt_key 打 inline hook，
#       用每个候选 key 试解 page1，抓到真 key 后打印、当场还原入口、自动卸载自己。
#       detour 是运行期生成的一小段机器码桩（尾跳回原函数），保证原函数留在
#       EDX 的轮数原样传回微信（见源码顶部的反汇编说明）。
#
#   wechat_inject   控制台程序  →  wechat_inject.exe
#       RemoteThread + LoadLibraryW，把上面那个 DLL 注入到指定进程。
#
# 构建（build 目录固定放仓库根的 build-demo）：
#   cmake -S cpp_hook_demo -B build-demo -A x64
#   cmake --build build-demo --config Release
#
# 说明：本目录是独立的实验工程，刻意不接入 Coding/ 的主构建与 cmake 子模块，
# 以便单独验证 hook 思路而不受产品代码约束；产品内的 hook 实现见 Coding/wechathook。
#
# 运行：
#   build-demo\bin\Release\wechat_inject.exe <微信主进程PID> ^
#       build-demo\bin\Release\wechat_keyhook.dll
#
# 抓到的 key 走 OutputDebugStringA，用 DebugView / WinDbg / VS 输出窗口看。
# =============================================================================

cmake_minimum_required(VERSION 3.20)

project(cpp_hook_demo VERSION 1.0.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "cpp_hook_demo 只支持 Windows：依赖 RemoteThread 注入和 VirtualProtect 等 Win32 API")
endif()

if(NOT MSVC)
    message(FATAL_ERROR "cpp_hook_demo 只针对 MSVC 编写（/utf-8、MSVC_RUNTIME_LIBRARY 等）")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 静态 CRT：DLL 被注入别人进程，不想额外依赖 vcruntime140.dll / msvcp140.dll
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# 产物集中到 bin/ 下，inject 找 DLL 只用看一个目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# 两个工程共用的编译参数：
#   /utf-8        源码里有中文注释和日志字符串，按 UTF-8 解析，避免 C4819 与乱码
#   /W4           严格警告，示例代码别有歧义
#   /permissive-  标准一致性
#   /EHsc         与源码注释里的 cl /EHsc 一致
add_compile_options(/utf-8 /W4 /permissive- /EHsc)

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# -----------------------------------------------------------------------------
# 项目 1：wechat_keyhook.dll
# -----------------------------------------------------------------------------
add_library(wechat_keyhook SHARED
    wechat_keyhook.cpp
)

# WIN32_LEAN_AND_MEAN 源码第 17 行自己已经定义了，这里不要再传，否则 C4005 宏重定义
target_compile_definitions(wechat_keyhook PRIVATE
    UNICODE
    _UNICODE
)

# C4702：FreeLibraryAndExitThread 后面那个 return 0 是示例保留的写法，MSVC 判定不可达
target_compile_options(wechat_keyhook PRIVATE /wd4702)

# bcrypt：用 BCryptDecrypt 试解 page1 校验候选 key（源码里的 pragma comment 也指向它）
target_link_libraries(wechat_keyhook PRIVATE bcrypt)

set_target_properties(wechat_keyhook PROPERTIES
    OUTPUT_NAME "wechat_keyhook"
    FOLDER "cpp_hook_demo"
)

# -----------------------------------------------------------------------------
# 项目 2：wechat_inject.exe
# -----------------------------------------------------------------------------
add_executable(wechat_inject
    wechat_inject.cpp
)

# wmain + LoadLibraryW 需要宽字符 API 宏；这个文件的源码没有自己定义 WIN32_LEAN_AND_MEAN
target_compile_definitions(wechat_inject PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
)

set_target_properties(wechat_inject PROPERTIES
    OUTPUT_NAME "wechat_inject"
    FOLDER "cpp_hook_demo"
)

# -----------------------------------------------------------------------------
# 顺手提示一下产物位置
# -----------------------------------------------------------------------------
message(STATUS "cpp_hook_demo: 产物输出到 ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/<Config>")
