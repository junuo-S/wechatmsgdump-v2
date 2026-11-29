wechatmsgdump_add_module_tests(msgcore
    decrypt/capturemonitor_test.cpp
    decrypt/databaseplan_test.cpp
    decrypt/decryptor_test.cpp
    decrypt/hookcapture_test.cpp
    decrypt/hookipc_test.cpp
    decrypt/keymatcher_test.cpp
    decrypt/merger_test.cpp
    integration/real_decrypt_test.cpp
    decrypt/reader_test.cpp
    decrypt/rungate_test.cpp
    decrypt/wechat4wal_test.cpp
    entry/com_entry_test.cpp
    entry/export_test.cpp
    runtime/event_hub_test.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/decryptor/abstractwechatdbdecryptor.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/decryptor/decryptorfactory.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/decryptor/pagefile.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/decryptor/wechat4wal.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/decryptor/wechatdbdecryptorv3.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/decryptor/wechatdbdecryptorv4.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/environment/wechatenvironmentlocator.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/hook/capturemonitor.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/hook/keymatcher.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/merger/wechatdbmerger.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/abstractwechatprocessreader.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/processreaderfactory.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/wechatprocessreaderv3.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/wechatprocessreaderv4.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/runtime/event_hub.cpp
)
target_link_libraries(msgcore_tests PRIVATE version)
target_link_libraries(msgcore_tests PRIVATE Version)
target_link_libraries(msgcore_tests PRIVATE OpenSSL::Crypto)
find_package(Qt6 COMPONENTS Sql REQUIRED)
target_link_libraries(msgcore_tests PRIVATE Qt6::Sql)
