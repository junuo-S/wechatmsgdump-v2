junuo_package(wechathook SHARED)
junuo_sources(
    src/aeshook.cpp
    src/aeshook.h
    src/hookservice.cpp
    src/hookservice.h
    src/wechathook.cpp
    ../include/hook_protocol.h
    ../include/hook_ipc.cpp
)
junuo_include_directories(../include ./src)
set_property(TARGET wechathook PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
    junuo_compile_options(/W4 /permissive- /utf-8 /guard:cf-)
endif()
target_link_options(wechathook PRIVATE /GUARD:NO)
