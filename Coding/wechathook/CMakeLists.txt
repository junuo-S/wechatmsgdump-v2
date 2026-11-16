junuo_package(wechathook SHARED)
junuo_sources(
    ipc.thrift
    src/aeshook.cpp
    src/aeshook.h
    src/capturetimer.cpp
    src/capturetimer.h
    src/controlsession.cpp
    src/controlsession.h
    src/hookservice.cpp
    src/hookservice.h
    src/keysink.cpp
    src/keysink.h
    src/wechathook.cpp
    ../include/hook_ipc.h
)
junuo_include_directories(../include ./src)
set_property(TARGET wechathook PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
junuo_compile_options(/W4 /permissive- /utf-8 /guard:cf-)
target_link_options(wechathook PRIVATE /GUARD:NO)
