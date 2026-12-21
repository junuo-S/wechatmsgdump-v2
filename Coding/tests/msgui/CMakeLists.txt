junuo_package(msgui_smoke CONSOLE)
junuo_sources(smoke.cpp)
junuo_target_warnings()
junuo_depends_on(msgui)
add_test(NAME msgui_smoke COMMAND msgui_smoke --self-test)
junuo_test_environment(msgui_smoke OFFSCREEN)

junuo_package(msgui_core_library_tests CONSOLE)
junuo_sources(
    core/core_module_test.cpp
    ../../msgui/src/core/core_module.cpp
    ../../msgui/src/core/core_module.h
)
junuo_include_directories(../../msgui/src ../../include)
junuo_use_packages(Qt6Core gtest)
junuo_target_warnings()
junuo_depends_on(msgcore)
add_test(NAME msgui_core_library_tests COMMAND msgui_core_library_tests)
junuo_test_environment(msgui_core_library_tests)

junuo_package(msgui_qml_tests CONSOLE)
junuo_sources(qml/quick_test_main.cpp)
junuo_use_packages(Qt6Core Qt6Gui Qt6Qml Qt6Quick Qt6QuickTest)
junuo_target_warnings()
junuo_depends_on(msgui)
set(MSGUI_QML_TEST_FILES
    qml/test_analytics.qml
    qml/test_contactprofile.qml
    qml/test_decryptpage.qml
    qml/test_detailspanel.qml
    qml/test_emojitext.qml
    qml/test_personcard.qml
)
foreach(qml_test_file IN LISTS MSGUI_QML_TEST_FILES)
    get_filename_component(qml_test_name "${qml_test_file}" NAME_WE)
    add_test(NAME "msgui_${qml_test_name}"
             COMMAND msgui_qml_tests -input "${CMAKE_CURRENT_SOURCE_DIR}/${qml_test_file}")
    junuo_test_environment("msgui_${qml_test_name}" OFFSCREEN)
endforeach()

junuo_package(msgui_image_tests CONSOLE)
junuo_sources(
    image/imageexport_test.cpp
    ../../msgui/src/export/imageclipboard.cpp
    ../../msgui/src/export/imageclipboard.h
    ../../msgui/src/export/imageexport.cpp
    ../../msgui/src/export/imageexport.h
    ../../msgui/src/export/imageexporterror.h
    ../../msgui/src/export/imagefilewriter.cpp
    ../../msgui/src/export/imagefilewriter.h
)
junuo_include_directories(../../msgui/src)
junuo_use_packages(Qt6Core Qt6Gui Qt6Test)
junuo_target_warnings()
add_test(NAME msgui_image_tests COMMAND msgui_image_tests)
junuo_test_environment(msgui_image_tests OFFSCREEN)

junuo_package(msgui_report_image_tests CONSOLE)
junuo_sources(
    image/reportimageexporter_test.cpp
    ../../msgui/src/export/imageclipboard.cpp
    ../../msgui/src/export/imageclipboard.h
    ../../msgui/src/export/imageexport.cpp
    ../../msgui/src/export/imageexport.h
    ../../msgui/src/export/imageexporterror.h
    ../../msgui/src/export/imagefilewriter.cpp
    ../../msgui/src/export/imagefilewriter.h
    ../../msgui/src/export/reportimageexporter.cpp
    ../../msgui/src/export/reportimageexporter.h
)
junuo_include_directories(../../msgui/src)
junuo_use_packages(Qt6Core Qt6Gui Qt6Qml Qt6Quick Qt6Test)
junuo_target_warnings()
target_compile_definitions(msgui_report_image_tests PRIVATE
    MSGUI_QML_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../../msgui/resource/qml")
add_test(NAME msgui_report_image_tests COMMAND msgui_report_image_tests)
junuo_test_environment(msgui_report_image_tests OFFSCREEN)

# Real window-manager coverage for the window-state round trip (maximize ->
# minimize -> taskbar restore). It runs on the Windows platform plugin instead
# of offscreen, since the regression lives in the native window state.
if (WIN32)
    junuo_package(msgui_window_tests CONSOLE)
    junuo_sources(
        window/window_controller_test.cpp
        ../../msgui/src/window/window_controller.cpp
        ../../msgui/src/window/window_controller.h
    )
    junuo_include_directories(../../msgui/src)
    junuo_use_packages(Qt6Core Qt6Gui Qt6Test)
    junuo_target_warnings()
    add_test(NAME msgui_window_tests COMMAND msgui_window_tests)
    junuo_test_environment(msgui_window_tests)
endif()
