wechatmsgdump_add_module_tests(msgcore
    decrypt/reader_test.cpp
    entry/com_entry_test.cpp
    entry/export_test.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/abstractwechatprocessreader.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/processreaderfactory.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/wechatprocessreaderv3.cpp
    ${PROJECT_SOURCE_DIR}/msgcore/src/decrypt/processreader/wechatprocessreaderv4.cpp
)
target_link_libraries(msgcore_tests PRIVATE version)

