junuo_package(msgcore_core STATIC)
junuo_sources(
    ../include/core_events.h
    ../include/core_interface.h
    ../include/core_types.h
    ../include/hook_protocol.h
    ../include/view_interface.h
    ../include/view_types.h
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
    src/view/codec/appmessagexml.cpp
    src/view/codec/appmessagexml.h
    src/view/codec/lz4blockdecoder.cpp
    src/view/codec/lz4blockdecoder.h
    src/view/codec/messagebodydecoder.cpp
    src/view/codec/messagebodydecoder.h
    src/view/codec/payloaddecoder.cpp
    src/view/codec/payloaddecoder.h
    src/view/codec/protobufreader.cpp
    src/view/codec/protobufreader.h
    src/view/codec/zstddecoder.cpp
    src/view/codec/zstddecoder.h
    src/view/common/messageclassifier.cpp
    src/view/common/messageclassifier.h
    src/view/common/previewbuilder.cpp
    src/view/common/previewbuilder.h
    src/view/common/textutil.cpp
    src/view/common/textutil.h
    src/view/database/schemaprober.cpp
    src/view/database/schemaprober.h
    src/view/database/sqliteconnection.cpp
    src/view/database/sqliteconnection.h
    src/view/database/viewlocator.cpp
    src/view/database/viewlocator.h
    src/view/manager/viewmanager.cpp
    src/view/manager/viewmanager.h
    src/view/parser/databaseparser.cpp
    src/view/parser/databaseparser.h
    src/view/parser/parserfactory.cpp
    src/view/parser/parserfactory.h
    src/view/parser/parserv3.cpp
    src/view/parser/parserv3.h
    src/view/parser/parserv4.cpp
    src/view/parser/parserv4.h
    src/view/service/namedirectory.cpp
    src/view/service/namedirectory.h
    src/view/service/viewdataset.cpp
    src/view/service/viewdataset.h
)
junuo_include_directories(. ./src ../include)
junuo_use_packages(Qt6Core OpenSSL Qt6Sql lz4)
find_package(zstd CONFIG REQUIRED)
if(TARGET zstd::libzstd_static)
    set(junuo_zstd_target zstd::libzstd_static)
elseif(TARGET zstd::libzstd_shared)
    set(junuo_zstd_target zstd::libzstd_shared)
else()
    set(junuo_zstd_target zstd::libzstd)
endif()
junuo_link_packages(${junuo_zstd_target})
set_target_properties(OpenSSL::Crypto PROPERTIES IMPORTED_GLOBAL TRUE)
junuo_compile_definitions(WECHATMSGDUMP_VERSION="${PROJECT_VERSION}" MSG_CORE_STATIC)
if(MSVC)
    junuo_compile_options(/W4 /permissive- /utf-8)
endif()
junuo_link_packages(junuolog)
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
