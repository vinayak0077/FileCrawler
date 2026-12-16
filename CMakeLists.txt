cmake_minimum_required(VERSION 3.25)

project(FileCrawler LANGUAGES CXX RC)

if(NOT MSVC)
    message(FATAL_ERROR "FileCrawler requires MSVC.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

file(GLOB FC_CORE_SOURCES CONFIGURE_DEPENDS src/core/*.cpp)
file(GLOB FC_PLATFORM_SOURCES CONFIGURE_DEPENDS src/platform/*.cpp)
file(GLOB FC_UI_SOURCES CONFIGURE_DEPENDS src/ui/*.cpp)
file(GLOB FC_TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)

function(fc_configure target)
    target_include_directories(${target} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_compile_definitions(${target} PRIVATE UNICODE _UNICODE NOMINMAX)
    target_compile_options(${target} PRIVATE
        "$<$<COMPILE_LANGUAGE:CXX>:/W4;/permissive->"
        "$<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:CXX>>:/O2;/GL>")
    target_link_options(${target} PRIVATE
        $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF /DEBUG:NONE>)
    target_link_libraries(${target} PRIVATE
        user32
        gdi32
        ole32
        shell32
        comctl32
        shlwapi
    )
endfunction()

add_executable(FileCrawler WIN32
    src/app/main.cpp
    src/app/app.cpp
    assets/app.rc
    ${FC_CORE_SOURCES}
    ${FC_PLATFORM_SOURCES}
    ${FC_UI_SOURCES}
)
fc_configure(FileCrawler)
target_link_libraries(FileCrawler PRIVATE runtimeobject)
# Project Crawler runs the script that sits next to the exe.
add_custom_command(TARGET FileCrawler POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${PROJECT_SOURCE_DIR}/project_crawler.py $<TARGET_FILE_DIR:FileCrawler>)

add_executable(FileCrawlerTests
    ${FC_TEST_SOURCES}
    ${FC_CORE_SOURCES}
    ${FC_PLATFORM_SOURCES}
)
fc_configure(FileCrawlerTests)

add_test(NAME FileCrawlerTests COMMAND FileCrawlerTests)

add_executable(FileCrawlerBench
    tests/bench/bench_main.cpp
    ${FC_CORE_SOURCES}
    ${FC_PLATFORM_SOURCES}
)
fc_configure(FileCrawlerBench)
target_link_libraries(FileCrawlerBench PRIVATE psapi)
