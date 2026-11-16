wechatmsgdump_add_module_tests(msgcore
    decrypt/capturecompletion_test.cpp
    decrypt/captureconfig_test.cpp
    decrypt/decryptor_test.cpp
    decrypt/hookipc_test.cpp
    decrypt/keymatcher_test.cpp
    integration/real_decrypt_test.cpp
    decrypt/reader_test.cpp
    entry/com_entry_test.cpp
    entry/export_test.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/decryptor/abstractwechatdbdecryptor.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/decryptor/decryptorfactory.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/decryptor/wechatdbdecryptorv3.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/decryptor/wechatdbdecryptorv4.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/hook/capturecompletion.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/hook/captureconfig.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/hook/keymatcher.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/hook/pageprobe.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/abstractwechatprocessreader.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/processreaderfactory.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/wechatprocessreaderv3.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/wechatprocessreaderv4.cpp
)
target_link_libraries(msgcore_tests PRIVATE version)
target_link_libraries(msgcore_tests PRIVATE Version)
target_link_libraries(msgcore_tests PRIVATE OpenSSL::Crypto)
