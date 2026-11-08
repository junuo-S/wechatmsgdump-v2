junuo_package(msgcore SHARED)
junuo_sources(
    def/msgcore.def
    ../include/core_events.h
    ../include/core_interface.h
    ../include/core_types.h
    src/base/com_base.h
    src/build/version.cpp
    src/build/version.h
    src/core/core_application.cpp
    src/core/core_application.h
    src/core/core_entry.cpp
    src/core/core_entry.h
    resource/configs/configs.qrc
    src/decrypt/decryptmanager.cpp
    src/decrypt/decryptmanager.h
    src/decrypt/pipeline/pipeline.cpp
    src/decrypt/pipeline/pipeline.h
    src/decrypt/decryptor/abstractwechatdbdecryptor.cpp
    src/decrypt/decryptor/abstractwechatdbdecryptor.h
    src/decrypt/decryptor/decryptorfactory.cpp
    src/decrypt/decryptor/decryptorfactory.h
    src/decrypt/decryptor/iwechatdbdecryptor.h
    src/decrypt/decryptor/wechatdbdecryptorv3.cpp
    src/decrypt/decryptor/wechatdbdecryptorv3.h
    src/decrypt/decryptor/wechatdbdecryptorv4.cpp
    src/decrypt/decryptor/wechatdbdecryptorv4.h
    src/decrypt/keycapture/keycapture.cpp
    src/decrypt/keycapture/keycapture.h
    src/decrypt/merger/wechatdbmerger.cpp
    src/decrypt/merger/wechatdbmerger.h
    src/decrypt/processreader/abstractwechatprocessreader.cpp
    src/decrypt/processreader/abstractwechatprocessreader.h
    src/decrypt/processreader/iwechatprocessreader.h
    src/decrypt/processreader/processreaderfactory.cpp
    src/decrypt/processreader/processreaderfactory.h
    src/decrypt/processreader/wechatprocessreaderv3.cpp
    src/decrypt/processreader/wechatprocessreaderv3.h
    src/decrypt/processreader/wechatprocessreaderv4.cpp
    src/decrypt/processreader/wechatprocessreaderv4.h
    src/main.cpp
    src/runtime/event_hub.cpp
    src/runtime/event_hub.h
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
