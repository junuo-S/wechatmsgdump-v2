junuo_package(msgui SHARED)
junuo_sources(
    junuo_moc
    def/msgui.def
    i18n/msgui_zh_CN.ts
    qml/qml.qrc
    src/bridge/core_client.cpp
    src/bridge/core_client.h
    src/main.cpp
)
junuo_include_directories(. ./src ../include)
junuo_use_packages(Qt6Core Qt6Gui Qt6Qml Qt6Quick Qt6QuickControls2)
junuo_link_packages(msgcore)
if(MSVC)
    junuo_compile_options(/W4 /permissive- /utf-8)
endif()
