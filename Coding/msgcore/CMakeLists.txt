junuo_package(msgcore SHARED)
junuo_sources(
    def/msgcore.def
    src/build/version.cpp
    src/core/core_application.cpp
    src/core/core_entry.cpp
    resource/configs/configs.qrc
    src/decrypt/decryptmanager.cpp
    src/decrypt/pipeline/pipeline.cpp
    src/decrypt/decryptor/abstractwechatdbdecryptor.cpp
    src/decrypt/decryptor/decryptorfactory.cpp
    src/decrypt/decryptor/wechatdbdecryptorv3.cpp
    src/decrypt/decryptor/wechatdbdecryptorv4.cpp
    src/decrypt/merger/wechatdbmerger.cpp
    src/decrypt/processreader/abstractwechatprocessreader.cpp
    src/decrypt/processreader/processreaderfactory.cpp
    src/decrypt/processreader/wechatprocessreaderv3.cpp
    src/decrypt/processreader/wechatprocessreaderv4.cpp
    src/main.cpp
    src/runtime/event_hub.cpp
)
junuo_include_directories(. ./src ../include)
junuo_use_packages(Qt6Core OpenSSL Qt6Sql)
set_target_properties(OpenSSL::Crypto PROPERTIES IMPORTED_GLOBAL TRUE)
junuo_compile_definitions(WECHATMSGDUMP_VERSION="${PROJECT_VERSION}")
junuo_compile_options(/W4 /permissive- /utf-8)
target_link_libraries(msgcore PRIVATE version)
target_link_libraries(msgcore PRIVATE psapi)
add_custom_command(TARGET msgcore POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:msgcore>/sqldrivers
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${Qt6Sql_DIR}/../../../plugins/sqldrivers/qsqlite.dll" $<TARGET_FILE_DIR:msgcore>/sqldrivers/qsqlite.dll
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${Qt6Sql_DIR}/../../../plugins/sqldrivers/qsqlited.dll" $<TARGET_FILE_DIR:msgcore>/sqldrivers/qsqlited.dll
)
