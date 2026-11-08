function(wechatmsgdump_add_module_tests module)
    junuo_package(${module}_tests CONSOLE)
    junuo_sources(${ARGN})
    junuo_include_directories(${PROJECT_SOURCE_DIR}/${module}/src ${PROJECT_SOURCE_DIR}/include)
    junuo_use_packages(gtest Qt6Core)
    junuo_link_packages(${module})
    junuo_compile_options(/W4 /permissive- /utf-8)
    add_test(NAME ${module}_tests COMMAND ${module}_tests)
    get_filename_component(qt_bin_dir "${Qt6_DIR}/../../../bin" ABSOLUTE)
    set_tests_properties(${module}_tests PROPERTIES ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${qt_bin_dir}")
endfunction()

add_subdirectory(msgcore)

get_filename_component(wechatmsgdump_qt_bin_dir "${Qt6_DIR}/../../../bin" ABSOLUTE)
add_test(NAME wechatmsgdump_smoke COMMAND $<TARGET_FILE:wechatmsgdump> --self-test)
set_tests_properties(wechatmsgdump_smoke PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
    ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${wechatmsgdump_qt_bin_dir}"
)
