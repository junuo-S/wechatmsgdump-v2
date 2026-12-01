junuo_package(junuolog SHARED)
junuo_sources(src/junuolog.cpp)
junuo_include_directories(../include)
junuo_use_packages(Qt6Core spdlog)
junuo_compile_definitions(JUNUOLOG_BUILD JUNUOLOG_SHARED)
set_target_properties(junuolog PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)
if(MSVC)
    junuo_compile_options(/W4 /permissive- /utf-8)
else()
    junuo_compile_options(-Wall -Wextra -Wpedantic)
endif()