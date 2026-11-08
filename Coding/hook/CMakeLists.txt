junuo_package(wxhook SHARED)
junuo_sources(
    src/hook.cpp
    src/hook_engine.cpp
    src/hook_engine.h
    src/key_sink.cpp
    src/key_sink.h
    src/locator.cpp
    src/locator.h
    src/module_info.cpp
    src/module_info.h
    src/profiles.cpp
    src/profiles.h
)
junuo_include_directories(. ./src)
junuo_use_packages(MinHook)
junuo_compile_options(/W4 /permissive- /utf-8)
