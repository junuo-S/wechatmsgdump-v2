junuo_package(msgui SHARED)
junuo_sources(
    def/msgui.def
    i18n/msgui_zh_CN.ts
    resource/resource.qrc
    src/bridge/avatar_image_provider.cpp
    src/bridge/avatar_image_provider.h
    src/bridge/decrypt_controller.cpp
    src/bridge/decrypt_controller.h
    src/bridge/viewer_controller.cpp
    src/bridge/viewer_controller.h
    src/core/core_module.cpp
    src/core/core_module.h
    src/export/imageclipboard.cpp
    src/export/imageclipboard.h
    src/export/imageexport.cpp
    src/export/imageexport.h
    src/export/imageexporterror.h
    src/export/imagefilewriter.cpp
    src/export/imagefilewriter.h
    src/export/reportimageexporter.cpp
    src/export/reportimageexporter.h
    src/main.cpp
    src/window/window_controller.cpp
    src/window/window_controller.h
)
junuo_include_directories(. ./src ../include)
junuo_use_packages(Qt6Core Qt6Gui Qt6Qml Qt6Quick Qt6QuickControls2)
junuo_link_packages(junuolog junuobase)
junuo_target_warnings()
junuo_depends_on(msgcore)
junuo_add_lupdate(msgui
    TS_FILES i18n/msgui_zh_CN.ts
    SOURCES resource/qml src
)
