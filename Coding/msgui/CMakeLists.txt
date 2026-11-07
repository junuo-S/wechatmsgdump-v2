junuo_package(msgui SHARED)
junuo_sources(
    def/msgui.def
    src/main.cpp
    src/bridge/core_client.h
    src/bridge/core_client.cpp
)
junuo_include_directories(. ./src)
junuo_use_packages(Qt6Core Qt6Gui Qt6Qml Qt6Quick Qt6QuickControls2)
junuo_link_packages(msgcore)
junuo_compile_options(/W4 /permissive- /utf-8)
set_target_properties(msgui PROPERTIES AUTOMOC ON)
qt6_add_resources(msgui "msgui_qml"
    PREFIX "/"
    FILES
        qml/Main.qml
)


