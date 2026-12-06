add_subdirectory(msgcore)
add_subdirectory(msgui)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../junuolog/tests ${CMAKE_CURRENT_BINARY_DIR}/junuolog)

# 翻译文件校验：源串必须是英文、译文完整、占位符一致（见 tools/validate_ts.py）。
find_program(JUNUO_PYTHON_EXECUTABLE NAMES python3 python)
if (JUNUO_PYTHON_EXECUTABLE)
    add_test(NAME msgui_ts_validate
        COMMAND ${JUNUO_PYTHON_EXECUTABLE}
                ${CMAKE_CURRENT_SOURCE_DIR}/tools/validate_ts.py
                ${CMAKE_CURRENT_SOURCE_DIR}/../msgui/i18n/msgui_zh_CN.ts)
else()
    message(STATUS "Python interpreter not found; msgui_ts_validate is disabled")
endif()
