junuo_add_test_module(msgcore
    decrypt/capturemonitor_test.cpp
    decrypt/databaseplan_test.cpp
    decrypt/decryptor_test.cpp
    decrypt/hookcapture_test.cpp
    decrypt/hookipc_test.cpp
    decrypt/keymatcher_test.cpp
    decrypt/merger_test.cpp
    integration/merger_real_test.cpp
    integration/real_decrypt_test.cpp
    decrypt/reader_test.cpp
    decrypt/rungate_test.cpp
    decrypt/wechat4wal_test.cpp
    entry/com_entry_test.cpp
    entry/export_test.cpp
    runtime/event_hub_test.cpp
    view/chatroomroster_test.cpp
    view/contactgrouping_test.cpp
    view/view_real_group_test.cpp
    view/view_real_integration_test.cpp
    view/viewcodec_test.cpp
    view/viewdatabase_test.cpp
    view/viewfixture.cpp
    view/viewparser_test.cpp
)
junuo_use_packages(Qt6Sql lz4 zstd OpenSSL)
junuo_link_packages(junuobase version Version)
junuo_test_tmp_environment(msgcore_tests)
