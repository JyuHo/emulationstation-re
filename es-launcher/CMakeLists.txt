# SPDX-License-Identifier: LGPL-3.0-or-later
#
# es-launcher: configures emulators and builds the command that starts a game.
# It is licensed under the LGPL 3.0 or later (see COPYING.LESSER), unlike the rest of
# EmulationStation-RE (MIT), because its generators are adapted from batocera-launch.
# It is built as a shared library so that ES only links to it dynamically.
#
# It only takes the XML documents of es-core, and nothing from es-app: ES fills a LaunchContext
# and calls it.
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

# The sources are compiled once, into an object library that both the shared library and the
# tests use, so that the tests can reach the internal classes the library does not export.
add_library(es-launcher-objects OBJECT
    src/Command.cpp
    src/EvdevLayout.cpp
    src/Generator.cpp
    src/LaunchContext.cpp
    src/Launcher.cpp
    src/Settings.cpp
    src/util/DecorationFiles.cpp
    src/util/Decorations.cpp
    src/util/EmulatorCommand.cpp
    src/util/Files.cpp
    src/util/Gamepad.cpp
    src/util/IniFile.cpp
    src/util/YamlFile.cpp
    src/retroarch/ConfigFile.cpp
    src/retroarch/Cores.cpp
    src/retroarch/CoresArcade.cpp
    src/retroarch/CoresAtari.cpp
    src/retroarch/CoresDreamcast.cpp
    src/retroarch/CoresHome.cpp
    src/retroarch/CoresMegaDrive.cpp
    src/retroarch/CoresN64.cpp
    src/retroarch/CoresNec.cpp
    src/retroarch/CoresNesSnes.cpp
    src/retroarch/CoresNintendo.cpp
    src/retroarch/CoresSaturn.cpp
    src/retroarch/CoresSony.cpp
    src/retroarch/CoresVice.cpp
    src/retroarch/RetroArchBezelCutout.cpp
    src/retroarch/RetroArchChallenge.cpp
    src/retroarch/RetroArchMatch.cpp
    src/retroarch/RetroArchControllers.cpp
    src/retroarch/RetroArchSession.cpp
    src/retroarch/RetroArchVideo.cpp
    src/retroarch/RetroArchGenerator.cpp
    src/duckstation/DuckStationBios.cpp
    src/duckstation/DuckStationControllers.cpp
    src/duckstation/DuckStationGenerator.cpp
    src/duckstation/DuckStationVideo.cpp
    src/dolphin/DolphinControllers.cpp
    src/dolphin/DolphinGenerator.cpp
    src/dolphin/DolphinShaders.cpp
    src/dolphin/DolphinProfiles.cpp
    src/dolphin/DolphinWiimotes.cpp
    src/pcsx2/Pcsx2Controllers.cpp
    src/pcsx2/Pcsx2Generator.cpp
    src/ppsspp/PpssppGenerator.cpp
    src/azahar/AzaharGenerator.cpp
    src/cemu/CemuGenerator.cpp
    src/xemu/XemuGenerator.cpp
    src/xemu/XemuEeprom.cpp
    src/xenia/XeniaGenerator.cpp
    src/rpcs3/Rpcs3Generator.cpp
    src/rpcs3/Rpcs3Input.cpp
    src/eden/EdenGenerator.cpp
    src/fritchii/FritchiiGenerator.cpp
    src/melonds/MelonDSGenerator.cpp
    src/mupen64plus/Mupen64PlusGenerator.cpp
    src/mupen64plus/Mupen64PlusInput.cpp
    src/dosbox/DosboxStagingGenerator.cpp
    src/scummvm/ScummVMGenerator.cpp
    src/stella/StellaGenerator.cpp
    src/supermodel/SupermodelGenerator.cpp
    src/ymir/YmirGenerator.cpp
    src/vita3k/Vita3KGenerator.cpp
    src/shadps4/ShadPS4Generator.cpp
    src/redream/RedreamGenerator.cpp
    src/hatari/HatariGenerator.cpp
    src/vice/ViceGenerator.cpp
    src/openmsx/OpenMSXGenerator.cpp
    # Cemu's settings are XML: the documents of ES, in Rust, built in with hidden symbols
    ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src/utils/JsonDocument.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src/utils/JsonValue.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src/utils/JsonValueEdit.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src/utils/XmlDocument.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src/utils/XmlNode.cpp
)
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
target_link_options(es-launcher PRIVATE -Wl,--exclude-libs,ALL)
target_include_directories(es-launcher PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
set_target_properties(es-launcher PROPERTIES
    VERSION 0.1.0
    SOVERSION 0
)

install(TARGETS es-launcher LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR})

if(ES_LAUNCHER_TESTS)
    enable_testing()

    # the generators register themselves from static initializers: link every object file,
    # even those no test function refers to
    add_executable(es-launcher-tests
        tests/launcher_tests.cpp
        tests/retroarch_tests.cpp
        tests/standalone_tests.cpp
        tests/main.cpp
        $<TARGET_OBJECTS:es-launcher-objects>
        # another reader checks the XML files
        ${CMAKE_CURRENT_SOURCE_DIR}/../external/pugixml/src/pugixml.cpp
    )
    target_link_libraries(es-launcher-tests PRIVATE es-rust)
    target_include_directories(es-launcher-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_CURRENT_SOURCE_DIR}/../external/pugixml/src
    )
    target_compile_options(es-launcher-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-launcher-tests COMMAND es-launcher-tests)
endif()
