junuo_package(wechat_keyhook SHARED)
junuo_sources(
    src/wechat_keyhook.cpp
)
junuo_compile_definitions(UNICODE _UNICODE)
junuo_compile_options(/wd4702)
junuo_link_packages(bcrypt)
junuo_target_static_crt()
junuo_target_warnings()
set_target_properties(wechat_keyhook PROPERTIES FOLDER cpp_hook_demo)

junuo_package(wechat_inject CONSOLE)
junuo_sources(
    src/wechat_inject.cpp
)
junuo_compile_definitions(UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
junuo_target_static_crt()
junuo_target_warnings()
set_target_properties(wechat_inject PROPERTIES FOLDER cpp_hook_demo)
