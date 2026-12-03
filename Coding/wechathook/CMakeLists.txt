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
junuo_target_static_crt()
junuo_target_warnings()
junuo_target_guard(FALSE)
