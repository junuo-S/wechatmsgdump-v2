junuo_package(msgcore STATIC)
junuo_sources(
    src/build/version.cpp
)
junuo_include_directories(. ./src)
junuo_compile_definitions(WECHATMSGDUMP_VERSION="${PROJECT_VERSION}")
junuo_compile_options(/W4 /permissive- /utf-8)
