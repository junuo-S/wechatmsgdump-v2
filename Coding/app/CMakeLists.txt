junuo_package(wechatmsgdump EXECUTABLE)
junuo_sources(
    src/main.cpp
)
target_link_libraries(wechatmsgdump PRIVATE shell32)
junuo_compile_options(/W4 /permissive- /utf-8)
option(WECHATMSGD_NO_ADMIN "Build without requireAdministrator for smoke testing" OFF)
if(NOT WECHATMSGD_NO_ADMIN)
    target_link_options(wechatmsgdump PRIVATE "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
endif()
