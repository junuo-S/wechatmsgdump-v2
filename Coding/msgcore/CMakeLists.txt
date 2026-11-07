junuo_package(msgcore SHARED)
junuo_sources(
    def/msgcore.def
    src/build/version.cpp
    src/main.cpp
    src/runtime/event_hub.cpp
)
junuo_include_directories(. ./src)
target_include_directories(msgcore PUBLIC ${PROJECT_SOURCE_DIR}/include)
junuo_compile_definitions(WECHATMSGDUMP_VERSION="${PROJECT_VERSION}")
junuo_compile_options(/W4 /permissive- /utf-8)
