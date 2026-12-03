configure_file(resource/app.rc.in ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)
junuo_package(wechatmsgdump EXECUTABLE)
junuo_sources(
    src/main.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/app.rc
)
junuo_include_directories(../include)
junuo_link_packages(junuobase shell32)
junuo_target_warnings()
junuo_target_requires_admin()
