junuo_package(msgcore SHARED)
junuo_sources(
    def/msgcore.def
    src/build/version.cpp
    src/core/core_application.cpp
    src/core/core_entry.cpp
    src/decrypt/decryptmanager.cpp
    src/decrypt/pipeline/pipeline.cpp
    src/decrypt/processreader/abstractwechatprocessreader.cpp
    src/decrypt/processreader/processreaderfactory.cpp
    src/decrypt/processreader/wechatprocessreaderv3.cpp
    src/decrypt/processreader/wechatprocessreaderv4.cpp
    src/main.cpp
    src/runtime/event_hub.cpp
)
junuo_include_directories(. ./src)
target_include_directories(msgcore PUBLIC ${PROJECT_SOURCE_DIR}/include)
junuo_use_packages(Qt6Core)
junuo_compile_definitions(WECHATMSGDUMP_VERSION="${PROJECT_VERSION}")
junuo_compile_options(/W4 /permissive- /utf-8)
target_link_libraries(msgcore PRIVATE version)

