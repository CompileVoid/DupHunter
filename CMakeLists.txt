cmake_minimum_required(VERSION 3.25)
project(DupHunter VERSION 0.5.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)
option(DUPHUNTER_ENABLE_SANITIZERS "Enable ASan/UBSan" OFF)
option(DUPHUNTER_ENABLE_GUI "Build Qt6-based GUI" ON)

find_package(unofficial-sqlite3 CONFIG REQUIRED)

add_library(dh_warnings INTERFACE)
if (MSVC)
    target_compile_options(dh_warnings INTERFACE /W4 /permissive- /WX)
else ()
    target_compile_options(dh_warnings INTERFACE
            -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Werror)
endif ()

add_library(dh_sanitizers INTERFACE)
if (DUPHUNTER_ENABLE_SANITIZERS)
    if (MSVC)
        target_compile_options(dh_sanitizers INTERFACE /fsanitize=address)
    else ()
        target_compile_options(dh_sanitizers INTERFACE
                -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(dh_sanitizers INTERFACE -fsanitize=address,undefined)
    endif ()
endif ()

add_library(duphunter_core
        src/core.cpp
        src/scanner.cpp
        src/thread_pool.cpp
        src/deduplication.cpp
        src/cli.cpp
        src/db.cpp
        src/file_cache.cpp
        src/path_utf8.cpp
        src/file_ops.cpp)
target_link_libraries(duphunter_core PUBLIC unofficial::sqlite3::sqlite3)
target_include_directories(duphunter_core PUBLIC include)
target_link_libraries(duphunter_core PUBLIC dh_sanitizers PRIVATE dh_warnings)

add_executable(duphunter src/main.cpp)
target_link_libraries(duphunter PRIVATE duphunter_core dh_warnings)

if (BUILD_TESTING)
    find_package(GTest CONFIG REQUIRED)
    add_executable(duphunter_tests
            tests/test_smoke.cpp
            tests/test_scanner.cpp
            tests/test_deduplication.cpp
            tests/test_cli.cpp
            tests/test_file_cache.cpp
            tests/test_path_utf8.cpp
            tests/test_file_ops.cpp)
    target_link_libraries(duphunter_tests PRIVATE duphunter_core dh_warnings GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(duphunter_tests)
endif ()

if (DUPHUNTER_ENABLE_GUI)
    set(CMAKE_AUTOMOC ON)
    find_package(Qt6 REQUIRED COMPONENTS Widgets Test)

    qt_add_executable(duphunter_gui
            src/gui/main_gui.cpp
            src/gui/main_window.cpp
            src/gui/main_window.h
            src/gui/scan_worker.cpp
            src/gui/scan_worker.h
            src/gui/dup_groups_model.cpp
            src/gui/dup_groups_model.h)
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        set_target_properties(duphunter_gui PROPERTIES WIN32_EXECUTABLE TRUE)
    endif()
    target_link_libraries(duphunter_gui PRIVATE duphunter_core Qt6::Widgets)

    if (BUILD_TESTING)
        qt_add_executable(gui_tests
                tests/gui/test_dup_groups_model.cpp
                src/gui/dup_groups_model.cpp
                src/gui/dup_groups_model.h)
        target_include_directories(gui_tests PRIVATE src/gui)   # ← тест видит заголовок
        target_link_libraries(gui_tests PRIVATE duphunter_core Qt6::Gui Qt6::Test)
        add_test(NAME gui_tests COMMAND gui_tests)
    endif ()
endif ()