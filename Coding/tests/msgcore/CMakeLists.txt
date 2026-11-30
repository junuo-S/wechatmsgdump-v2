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
    view/view_real_integration_test.cpp
)
target_link_libraries(msgcore_tests PRIVATE version)
target_link_libraries(msgcore_tests PRIVATE Version)
target_link_libraries(msgcore_tests PRIVATE OpenSSL::Crypto)
find_package(Qt6 COMPONENTS Sql REQUIRED)
target_link_libraries(msgcore_tests PRIVATE Qt6::Sql)
