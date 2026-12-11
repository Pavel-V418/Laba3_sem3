cmake_minimum_required(VERSION 3.24)
project(Laba3_sem3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(laba3_core INTERFACE)
target_include_directories(laba3_core INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_features(laba3_core INTERFACE cxx_std_17)

add_executable(Laba3_sem3
    src/main.cpp
    src/ui/benchmark_menu.cpp
    src/ui/benchmark_menu.hpp
    src/ui/campus_menu.cpp
    src/ui/campus_menu.hpp
    src/ui/console_input.hpp
    src/ui/console_input.tpp
    src/ui/console_menu.hpp
    src/ui/console_menu.cpp
    src/ui/generator/graph_generator.hpp
    src/ui/generator/graph_generator.tpp
    src/ui/benchmark/dijkstra_benchmark.hpp
    src/ui/benchmark/dijkstra_benchmark.tpp
    src/ui/benchmark/timer.hpp
    src/ui/benchmark/timer.tpp
    src/ui/dictionary/hash_table.hpp
    src/ui/dictionary/hash_table.tpp
    src/ui/dictionary/i_dictionary.hpp
    src/ui/dictionary/i_dictionary.tpp
    src/ui/dictionary/i_iterator.hpp
    src/ui/dictionary/i_iterator.tpp
    src/ui/hash/hash_functions.hpp
    src/ui/hash/hash_functions.tpp
    src/ui/common/pair.hpp
    src/ui/common/pair.tpp
    src/ui/common/exception.hpp
    src/ui/common/exception.tpp
    src/ui/common/composite_key.hpp
    src/ui/common/composite_key.tpp
)
target_include_directories(Laba3_sem3 PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(Laba3_sem3 PRIVATE laba3_core)
target_compile_definitions(Laba3_sem3 PRIVATE LABA3_BUILD_CONFIG="$<CONFIG>")

if (WIN32)
    add_executable(Laba3_campus_gui WIN32
        src/gui/campus_window.cpp
        src/gui/campus_view.cpp
        src/gui/campus_view.hpp
    )
    target_compile_definitions(Laba3_campus_gui PRIVATE UNICODE _UNICODE NOMINMAX)
    if (MSVC)
        target_compile_options(Laba3_campus_gui PRIVATE /utf-8)
    elseif (MINGW)
        target_link_options(Laba3_campus_gui PRIVATE -static-libgcc -static-libstdc++)
        get_filename_component(mingw_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
        if (EXISTS "${mingw_bin_dir}/libwinpthread-1.dll")
            add_custom_command(TARGET Laba3_campus_gui POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${mingw_bin_dir}/libwinpthread-1.dll"
                    "$<TARGET_FILE_DIR:Laba3_campus_gui>/libwinpthread-1.dll"
                VERBATIM
            )
        endif()
    endif()
    target_link_libraries(Laba3_campus_gui PRIVATE laba3_core gdiplus user32 gdi32)
endif()

option(LABA3_BUILD_TESTS "Build GoogleTest tests" ON)

if (LABA3_BUILD_TESTS)
    include(FetchContent)
    enable_testing()

    if (MSVC)
        set(gtest_force_shared_crt ON CACHE BOOL "Use the shared MSVC runtime for GoogleTest")
    endif()

    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
        URL_HASH SHA256=f179ec217f9b3b3f3c6e8b02d3e7eda997b49e4ce26d6b235c9053bec9c0bf9f
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(googletest)

    add_executable(laba3_tests
        tests/lr2_containers_test.cpp
        tests/graph_test.cpp
        tests/dijkstra_scan_test.cpp
        tests/indexed_min_heap_test.cpp
        tests/dijkstra_heap_test.cpp
        tests/campus_delivery_test.cpp
        tests/graph_generator_test.cpp
        tests/graph_coloring_test.cpp
        tests/dijkstra_benchmark_test.cpp
        tests/dijkstra_trace_test.cpp
    )
    target_link_libraries(laba3_tests PRIVATE laba3_core GTest::gtest_main)
    # Генератор, бенчмарк и хеш-таблица ЛР2 лежат в src/ui, тесты подключают их оттуда
    target_include_directories(laba3_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

    include(GoogleTest)
    gtest_discover_tests(laba3_tests)
endif()
