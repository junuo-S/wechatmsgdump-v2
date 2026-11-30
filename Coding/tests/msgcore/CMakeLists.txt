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
    view/viewcodec_test.cpp
    view/viewdatabase_test.cpp
    view/viewfixture.cpp
    view/viewparser_test.cpp
)
target_link_libraries(msgcore_tests PRIVATE version)
target_link_libraries(msgcore_tests PRIVATE Version)
target_link_libraries(msgcore_tests PRIVATE OpenSSL::Crypto)
find_package(Qt6 COMPONENTS Sql REQUIRED)
target_link_libraries(msgcore_tests PRIVATE Qt6::Sql)
find_package(lz4 CONFIG REQUIRED)
find_package(zstd CONFIG REQUIRED)
target_link_libraries(msgcore_tests PRIVATE lz4::lz4)
if(TARGET zstd::libzstd_static)
    target_link_libraries(msgcore_tests PRIVATE zstd::libzstd_static)
elseif(TARGET zstd::libzstd_shared)
    target_link_libraries(msgcore_tests PRIVATE zstd::libzstd_shared)
else()
    target_link_libraries(msgcore_tests PRIVATE zstd::libzstd)
endif()
file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/tmp")
set_tests_properties(msgcore_tests PROPERTIES ENVIRONMENT "TMP=${CMAKE_BINARY_DIR}/tmp;TEMP=${CMAKE_BINARY_DIR}/tmp")
