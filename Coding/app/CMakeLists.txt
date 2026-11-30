configure_file(resource/app.rc.in ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)
junuo_package(wechatmsgdump EXECUTABLE)
junuo_sources(
    src/main.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/app.rc
)
target_link_libraries(wechatmsgdump PRIVATE shell32)
if(MSVC)
    junuo_compile_options(/W4 /permissive- /utf-8)
endif()
target_link_options(wechatmsgdump PRIVATE "/MANIFESTUAC:level='requireAdministrator' uiAccess='false'")
