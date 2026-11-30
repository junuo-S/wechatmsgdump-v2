junuo_package(msgcore_core STATIC)
junuo_sources(
    ../include/core_events.h
    ../include/core_interface.h
    ../include/core_types.h
    ../include/hook_protocol.h
    ../include/hook_ipc.cpp
    src/base/com_base.h
    src/build/version.cpp
    src/build/version.h
    src/core/core_application.cpp
    src/core/core_application.h
    src/core/core_entry.cpp
    src/core/core_entry.h
    src/decrypt/decryptmanager.cpp
    src/decrypt/decryptmanager.h
    src/decrypt/environment/wechatenvironmentlocator.cpp
    src/decrypt/environment/wechatenvironmentlocator.h
    src/decrypt/hook/capturemonitor.cpp
    src/decrypt/hook/capturemonitor.h
    src/decrypt/hook/hookcapture.cpp
    src/decrypt/hook/hookcapture.h
    src/decrypt/hook/hooksession.cpp
    src/decrypt/hook/hooksession.h
    src/decrypt/hook/keymatcher.cpp
    src/decrypt/hook/keymatcher.h
    src/decrypt/pipeline/pipeline.cpp
    src/decrypt/pipeline/pipeline.h
    src/decrypt/pipeline/rungate.h
    src/decrypt/decryptor/abstractwechatdbdecryptor.cpp
    src/decrypt/decryptor/abstractwechatdbdecryptor.h
    src/decrypt/decryptor/decryptorfactory.cpp
    src/decrypt/decryptor/decryptorfactory.h
    src/decrypt/decryptor/iwechatdbdecryptor.h
    src/utils/utils.cpp
    src/utils/utils.h
    src/decrypt/decryptor/wechat4page.h
    src/decrypt/decryptor/wechat4wal.cpp
    src/decrypt/decryptor/wechat4wal.h
    src/decrypt/decryptor/wechatdbdecryptorv3.cpp
    src/decrypt/decryptor/wechatdbdecryptorv3.h
    src/decrypt/decryptor/wechatdbdecryptorv4.cpp
    src/decrypt/decryptor/wechatdbdecryptorv4.h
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
junuo_compile_definitions(WECHATMSGDUMP_VERSION="${PROJECT_VERSION}" MSG_CORE_STATIC)
if(MSVC)
    junuo_compile_options(/W4 /permissive- /utf-8)
endif()
junuo_link_packages(psapi)
junuo_link_packages(advapi32)
junuo_link_packages(Version)

junuo_package(msgcore SHARED)
junuo_sources(
    def/msgcore.def
    resource/configs/configs.qrc
)
junuo_include_directories(. ./src ../include)
junuo_use_packages(Qt6Core)
if(MSVC)
    junuo_compile_options(/W4 /permissive- /utf-8)
endif()
junuo_link_packages("$<LINK_LIBRARY:WHOLE_ARCHIVE,msgcore_core>")
add_custom_command(TARGET msgcore POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_FILE_DIR:msgcore>/sqldrivers
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${Qt6Sql_DIR}/../../../plugins/sqldrivers/qsqlite.dll" $<TARGET_FILE_DIR:msgcore>/sqldrivers/qsqlite.dll
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${Qt6Sql_DIR}/../../../plugins/sqldrivers/qsqlited.dll" $<TARGET_FILE_DIR:msgcore>/sqldrivers/qsqlited.dll
)
add_custom_command(TARGET msgcore POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:wechathook>" "$<TARGET_FILE_DIR:msgcore>/wechathook.dll"
)
add_dependencies(msgcore wechathook)