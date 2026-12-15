junuo_package(msgui_smoke CONSOLE)
junuo_sources(smoke.cpp)
junuo_target_warnings()
junuo_depends_on(msgui)
add_test(NAME msgui_smoke COMMAND msgui_smoke --self-test)
junuo_test_environment(msgui_smoke OFFSCREEN)

# QML-level tests for the shared person card and the contact details pane. The
# test cases import the production components by relative path, so no copy of
# the shipped QML is involved.
junuo_package(msgui_qml_tests CONSOLE)
junuo_sources(qml/quick_test_main.cpp)
junuo_use_packages(Qt6Core Qt6Gui Qt6Qml Qt6Quick Qt6QuickTest)
junuo_target_warnings()
# The components load icons from the msgui resource bundle, so the test links
# the module exactly like the shipped application does.
junuo_depends_on(msgui)
add_test(NAME msgui_qml_tests
         COMMAND msgui_qml_tests -input ${CMAKE_CURRENT_SOURCE_DIR}/qml)
junuo_test_environment(msgui_qml_tests OFFSCREEN)
