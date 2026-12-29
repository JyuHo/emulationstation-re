# SPDX-License-Identifier: LGPL-3.0-or-later
#
# es-launcher: configures emulators and builds the command that starts a game.
# It is licensed under the LGPL 3.0 or later (see COPYING.LESSER), unlike the rest of
# EmulationStation-RE (MIT), because its generators are adapted from batocera-launch.
# It is built as a shared library so that ES only links to it dynamically.
#
# The emulators are in Rust (rust/es-launch): the C++ code is the interface that ES calls with a
# LaunchContext. It takes nothing from es-app.
# It can also be built on its own: cmake -S es-launcher -B build-launcher

cmake_minimum_required(VERSION 3.25)

if(NOT DEFINED PROJECT_NAME)
    project(es-launcher LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 23)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    include(GNUInstallDirs)
    set(ES_LAUNCHER_STANDALONE ON)
    list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/../CMake/Packages)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../rust rust)
endif()

option(ES_LAUNCHER_TESTS "Build the es-launcher tests" ${ES_LAUNCHER_STANDALONE})

# es-launcher has its own version, that changes when its code changes: the patch is the number of commits
# that touched es-launcher/ or rust/es-launch/ (the one that created it is 0). A release can pass
# -DES_LAUNCHER_VERSION=<version> as for ES_VERSION. SOVERSION is the interface version and only changes with it.
set(ES_LAUNCHER_VERSION "" CACHE STRING "es-launcher version (default: 0.1.<commits touching it>)")
if(NOT ES_LAUNCHER_VERSION)
    set(ES_LAUNCHER_VERSION "0.1.0")
    find_package(Git QUIET)
    if(GIT_FOUND)
        execute_process(
            COMMAND ${GIT_EXECUTABLE} rev-list --count HEAD -- es-launcher rust/es-launch
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/.."
            OUTPUT_VARIABLE ES_LAUNCHER_COMMITS
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET
        )
        if(ES_LAUNCHER_COMMITS MATCHES "^[0-9]+$" AND ES_LAUNCHER_COMMITS GREATER 1)
            math(EXPR ES_LAUNCHER_PATCH "${ES_LAUNCHER_COMMITS} - 1")
            set(ES_LAUNCHER_VERSION "0.1.${ES_LAUNCHER_PATCH}")
        endif()
    endif()
endif()
message("-- es-launcher version: ${ES_LAUNCHER_VERSION}")

# The sources are compiled once, into an object library that both the shared library and the
# tests use, so that the tests can reach the internal classes the library does not export.
set(ES_LAUNCHER_SOURCES
    src/Command.cpp
    src/EvdevLayout.cpp
    src/EvdevLayoutRead.cpp
    src/Generator.cpp
    src/LaunchContext.cpp
    src/Launcher.cpp
    src/FindCore.cpp
    src/LaunchView.cpp
    src/RustGenerator.cpp
    src/Settings.cpp
)
include(${CMAKE_CURRENT_SOURCE_DIR}/../CMake/Utils/WindowsSources.cmake)
es_windows_sources(ES_LAUNCHER_SOURCES)
add_library(es-launcher-objects OBJECT ${ES_LAUNCHER_SOURCES})
target_link_libraries(es-launcher-objects PRIVATE es-rust)

target_include_directories(es-launcher-objects
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src
)
target_compile_definitions(es-launcher-objects PRIVATE ES_LAUNCHER_BUILDING)
target_compile_options(es-launcher-objects PRIVATE -Wall -Wextra)
set_target_properties(es-launcher-objects PROPERTIES
    POSITION_INDEPENDENT_CODE ON
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

add_library(es-launcher SHARED $<TARGET_OBJECTS:es-launcher-objects>)
# ES has its own copy of the Rust library: the one in here must not be seen from outside
target_link_libraries(es-launcher PRIVATE es-rust)
# (a DLL only shows what is marked ES_LAUNCHER_API)
if(NOT WIN32)
    target_link_options(es-launcher PRIVATE -Wl,--exclude-libs,ALL)
endif()
target_include_directories(es-launcher PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
set_target_properties(es-launcher PROPERTIES
    VERSION ${ES_LAUNCHER_VERSION}
    SOVERSION 0
)

install(TARGETS es-launcher
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

if(ES_LAUNCHER_TESTS)
    enable_testing()

    # the generators register themselves from static initializers: link every object file,
    # even those no test function refers to
    add_executable(es-launcher-tests
        tests/launcher_tests.cpp
        tests/RetroArchFile.cpp
        tests/RetroArchRun.cpp
        tests/retroarch_tests.cpp
        tests/standalone_tests.cpp
        tests/main.cpp
        # to read what the launcher writes
        tests/util/EmulatorCommand.cpp
        tests/util/Files.cpp
        tests/util/Gamepad.cpp
        tests/util/IniFile.cpp
        tests/util/YamlFile.cpp
        tests/xemu/XemuEeprom.cpp
        $<TARGET_OBJECTS:es-launcher-objects>
        # another reader checks the XML files
        ${CMAKE_CURRENT_SOURCE_DIR}/../external/pugixml/src/pugixml.cpp
    )
    target_link_libraries(es-launcher-tests PRIVATE es-rust)
    target_include_directories(es-launcher-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src
        ${CMAKE_CURRENT_SOURCE_DIR}/../external/pugixml/src
    )
    target_compile_options(es-launcher-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-launcher-tests COMMAND es-launcher-tests)
endif()
