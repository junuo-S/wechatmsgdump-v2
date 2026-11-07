junuo_package(wechatmsgdump EXECUTABLE)
junuo_sources(
    src/main.cpp
)
target_link_libraries(wechatmsgdump PRIVATE shell32)
junuo_compile_options(/W4 /permissive- /utf-8)

