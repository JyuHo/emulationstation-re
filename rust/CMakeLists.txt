# The Rust part of ES: one static library, built by Cargo, that the C++ code links as es-rust.
# Cargo decides by itself what to rebuild, so it runs at every build. It never uses the network.

find_program(CARGO_EXECUTABLE cargo)
if(NOT CARGO_EXECUTABLE)
    message(FATAL_ERROR "cargo not found: ES needs Rust 1.85 or newer")
endif()

set(ES_CARGO_TARGET_DIR ${CMAKE_CURRENT_BINARY_DIR}/target)
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(ES_CARGO_PROFILE dev)
    set(ES_CARGO_OUTPUT debug)
else()
    set(ES_CARGO_PROFILE release)
    set(ES_CARGO_OUTPUT release)
endif()
# for another system (-DES_CARGO_TARGET=x86_64-pc-windows-gnullvm), Cargo writes in a folder of its name
set(ES_CARGO_TARGET "" CACHE STRING "Rust target (default: the one of the computer)")
if(ES_CARGO_TARGET)
    set(ES_CARGO_OUTPUT ${ES_CARGO_TARGET}/${ES_CARGO_OUTPUT})
endif()
set(ES_RUST_LIBRARY ${ES_CARGO_TARGET_DIR}/${ES_CARGO_OUTPUT}/libes_rust.a)

set(ES_CARGO_ARGUMENTS --locked --offline
    --manifest-path ${CMAKE_CURRENT_SOURCE_DIR}/Cargo.toml --target-dir ${ES_CARGO_TARGET_DIR})

add_custom_target(es-rust-build
    COMMAND ${CARGO_EXECUTABLE} build --quiet --package es-ffi --profile ${ES_CARGO_PROFILE}
        "$<$<BOOL:${ES_CARGO_TARGET}>:--target=${ES_CARGO_TARGET}>" ${ES_CARGO_ARGUMENTS}
    COMMAND_EXPAND_LISTS
    BYPRODUCTS ${ES_RUST_LIBRARY}
    COMMENT "Building the Rust library"
    VERBATIM)

# Imported, so that CMake puts what it needs after it: the linker of MinGW wants them in this order
add_library(es-rust-library STATIC IMPORTED GLOBAL)
set_target_properties(es-rust-library PROPERTIES IMPORTED_LOCATION ${ES_RUST_LIBRARY})
target_link_libraries(es-rust-library INTERFACE ${CURL_LIBRARIES})
if(WIN32)
    # what the standard library of Rust uses
    target_link_libraries(es-rust-library INTERFACE ws2_32 userenv ntdll bcrypt advapi32 synchronization)
endif()

add_library(es-rust INTERFACE)
add_dependencies(es-rust es-rust-build)
target_include_directories(es-rust INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/es-ffi/include)
target_link_libraries(es-rust INTERFACE es-rust-library)

if(ES_TESTS)
    # The old code of the parity tests is the last one to need it
    find_package(RapidJSON REQUIRED)

    add_test(NAME es-rust-unit-tests
        COMMAND ${CARGO_EXECUTABLE} test --quiet --workspace ${ES_CARGO_ARGUMENTS})

    # the new code against the C++ code it replaced
    add_executable(es-rust-hash-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/hash_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/md5.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/md5_transform.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Sha256.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/Sha256.cpp)
    target_include_directories(es-rust-hash-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-hash-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-hash-parity-tests COMMAND es-rust-hash-parity-tests)

    file(GLOB ES_REFERENCE_TEXT ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/StringUtil*.cpp)
    file(GLOB ES_STRINGUTIL ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtil*.cpp)
    foreach(ES_PARITY_TEST text compare unicode)
        set(ES_PARITY_TARGET es-rust-${ES_PARITY_TEST}-parity-tests)
        add_executable(${ES_PARITY_TARGET}
            ${CMAKE_CURRENT_SOURCE_DIR}/tests/${ES_PARITY_TEST}_parity_tests.cpp
            ${ES_REFERENCE_TEXT} ${ES_STRINGUTIL})
        target_include_directories(${ES_PARITY_TARGET} PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
        target_link_libraries(${ES_PARITY_TARGET} PRIVATE es-rust)
        add_test(NAME ${ES_PARITY_TARGET} COMMAND ${ES_PARITY_TARGET})
    endforeach()

    add_executable(es-rust-time-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/time_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/TimeUtil.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${ES_REFERENCE_TEXT} ${ES_STRINGUTIL})
    target_include_directories(es-rust-time-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-time-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-time-parity-tests COMMAND es-rust-time-parity-tests)

    add_executable(es-rust-path-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/path_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${ES_REFERENCE_TEXT} ${ES_STRINGUTIL})
    target_include_directories(es-rust-path-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-path-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-path-parity-tests COMMAND es-rust-path-parity-tests)

    file(GLOB ES_REFERENCE_EXPRESSION ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/MathExpr*.cpp)
    add_executable(es-rust-expression-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/expression_parity_tests.cpp
        ${ES_REFERENCE_EXPRESSION}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/HtmlColor.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/HtmlColor.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExpr.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExprMethods.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExprServices.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-expression-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-expression-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-expression-parity-tests COMMAND es-rust-expression-parity-tests)

    add_executable(es-rust-bindings-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldBindings.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/BindingObjects.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/HtmlColor.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExpr.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExprMethods.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExprServices.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-bindings-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-bindings-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-bindings-parity-tests COMMAND es-rust-bindings-parity-tests)

    file(GLOB ES_FILE_SYSTEM ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystem*.cpp)
    add_executable(es-rust-file-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/file_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/FileSystemFiles.cpp
        ${ES_FILE_SYSTEM}
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_REFERENCE_TEXT} ${ES_STRINGUTIL})
    target_include_directories(es-rust-file-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-file-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-file-parity-tests COMMAND es-rust-file-parity-tests)

    add_executable(es-rust-zip-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/zip_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-zip-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-zip-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-zip-parity-tests COMMAND es-rust-zip-parity-tests)

    add_executable(es-rust-game-hashes-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_hashes_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-game-hashes-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-game-hashes-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-hashes-parity-tests COMMAND es-rust-game-hashes-parity-tests)

    add_executable(es-rust-disk-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/disk_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/FileSystemDisk.cpp
        ${ES_FILE_SYSTEM}
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-disk-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-disk-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-disk-parity-tests COMMAND es-rust-disk-parity-tests)
    add_test(NAME es-rust-disk-without-cache-parity-tests COMMAND es-rust-disk-parity-tests)
    set_tests_properties(es-rust-disk-without-cache-parity-tests PROPERTIES ENVIRONMENT ES_TEST_NO_CACHE=1)

    add_executable(es-rust-change-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/change_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/FileSystemChange.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/FileSystemDisk.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/FileSystemFiles.cpp
        ${ES_FILE_SYSTEM}
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_REFERENCE_TEXT} ${ES_STRINGUTIL})
    target_include_directories(es-rust-change-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-change-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-change-parity-tests COMMAND es-rust-change-parity-tests)
    add_test(NAME es-rust-change-without-cache-parity-tests COMMAND es-rust-change-parity-tests)
    set_tests_properties(es-rust-change-without-cache-parity-tests PROPERTIES ENVIRONMENT ES_TEST_NO_CACHE=1)

    add_executable(es-rust-config-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/config_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/SystemConf.cpp)
    target_include_directories(es-rust-config-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-config-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-config-parity-tests COMMAND es-rust-config-parity-tests)

    add_executable(es-rust-uri-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/uri_parity_tests.cpp)
    target_include_directories(es-rust-uri-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-uri-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-uri-parity-tests COMMAND es-rust-uri-parity-tests)

    add_executable(es-rust-ini-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ini_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/IniFile.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/Files.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/IniFile.cpp)
    target_include_directories(es-rust-ini-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-launcher/include ${CMAKE_SOURCE_DIR}/es-launcher/src ${CMAKE_SOURCE_DIR}/es-launcher/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-ini-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-ini-parity-tests COMMAND es-rust-ini-parity-tests)

    add_executable(es-rust-yaml-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/yaml_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/YamlFile.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/YamlParser.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/YamlSerializer.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/Files.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/YamlFile.cpp)
    target_include_directories(es-rust-yaml-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-launcher/include ${CMAKE_SOURCE_DIR}/es-launcher/src ${CMAKE_SOURCE_DIR}/es-launcher/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-yaml-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-yaml-parity-tests COMMAND es-rust-yaml-parity-tests)

    add_executable(es-rust-decorations-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/decorations_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DecorationFiles.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Decorations.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/LaunchContext.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/Settings.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/DecorationFiles.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/Decorations.cpp)
    target_include_directories(es-rust-decorations-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-launcher/include ${CMAKE_SOURCE_DIR}/es-launcher/src ${CMAKE_SOURCE_DIR}/es-launcher/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-decorations-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-decorations-parity-tests COMMAND es-rust-decorations-parity-tests)

    add_executable(es-rust-game-id-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_id_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/GameIdentity.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/IsoImage.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/N3dsRom.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/N64Rom.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/N64Identity.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/MupenDatabase.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/GameIdentity.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/N64Identity.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp)
    target_include_directories(es-rust-game-id-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-game-id-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-id-parity-tests COMMAND es-rust-game-id-parity-tests)

    add_executable(es-rust-xbox-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/xbox_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/XemuEeprom.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/xemu/XemuEeprom.cpp)
    target_include_directories(es-rust-xbox-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-launcher/src ${CMAKE_SOURCE_DIR}/es-launcher/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-xbox-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-xbox-parity-tests COMMAND es-rust-xbox-parity-tests)

    add_executable(es-rust-pad-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/pad_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/EvdevLayout.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/EvdevLayout.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/EvdevLayoutRead.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/LaunchContext.cpp)
    target_include_directories(es-rust-pad-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-launcher/include ${CMAKE_SOURCE_DIR}/es-launcher/src)
    target_link_libraries(es-rust-pad-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-pad-parity-tests COMMAND es-rust-pad-parity-tests)

    add_executable(es-rust-gamepad-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/gamepad_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldGamepad.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/LaunchContext.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/Gamepad.cpp)
    target_include_directories(es-rust-gamepad-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-launcher/include ${CMAKE_SOURCE_DIR}/es-launcher/src ${CMAKE_SOURCE_DIR}/es-launcher/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-gamepad-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-gamepad-parity-tests COMMAND es-rust-gamepad-parity-tests)

    add_executable(es-rust-launch-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/launch_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DosboxStagingGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/MelonDSGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/AzaharGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DuckStationBios.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DuckStationControllers.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DuckStationGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DuckStationVideo.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Pcsx2Controllers.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Pcsx2Generator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/PpssppGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/SupermodelGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/YmirGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CemuGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DolphinControllers.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DolphinGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DolphinProfiles.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DolphinShaders.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/DolphinWiimotes.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/EdenGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/FritchiiGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Rpcs3Generator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Rpcs3Input.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/HatariGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Mupen64PlusGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Mupen64PlusInput.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OpenMSXGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RedreamGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/ViceGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/XeniaGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/ConfigFile.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Cores.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresArcade.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresAtari.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresDreamcast.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresHome.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresMegaDrive.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresN64.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresNec.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresNesSnes.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresNintendo.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresSaturn.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresSony.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CoresVice.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RetroArchBezelCutout.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RetroArchChallenge.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RetroArchControllers.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RetroArchGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RetroArchMatch.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RetroArchSession.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RetroArchVideo.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/ScummVMGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/ShadPS4Generator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/StellaGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Vita3KGenerator.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/XemuGenerator.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/EvdevLayout.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/EvdevLayoutRead.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/Generator.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/LaunchContext.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/Launcher.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/LaunchView.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/RustGenerator.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/Settings.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/DecorationFiles.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/Decorations.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/EmulatorCommand.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/Files.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/Gamepad.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/IniFile.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/util/YamlFile.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/tests/xemu/XemuEeprom.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValue.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValueEdit.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp)
    target_include_directories(es-rust-launch-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-launcher/include ${CMAKE_SOURCE_DIR}/es-launcher/src ${CMAKE_SOURCE_DIR}/es-launcher/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-launch-parity-tests PRIVATE es-rust)
    # in parts, that can run at the same time
    add_test(NAME es-rust-launch-parity-tests-1
        COMMAND es-rust-launch-parity-tests stella dosbox_staging scummvm melonds openmsx)
    add_test(NAME es-rust-launch-parity-tests-2
        COMMAND es-rust-launch-parity-tests shadps4 vita3k xemu hatari)
    add_test(NAME es-rust-launch-parity-tests-3
        COMMAND es-rust-launch-parity-tests redream xenia-edge mupen64plus vice)
    add_test(NAME es-rust-launch-parity-tests-4
        COMMAND es-rust-launch-parity-tests ymir supermodel azahar)
    add_test(NAME es-rust-launch-parity-tests-5
        COMMAND es-rust-launch-parity-tests ppsspp pcsx2 duckstation)
    add_test(NAME es-rust-launch-parity-tests-6
        COMMAND es-rust-launch-parity-tests cemu eden fritchii)
    add_test(NAME es-rust-launch-parity-tests-7
        COMMAND es-rust-launch-parity-tests rpcs3 dolphin)
    add_test(NAME es-rust-launch-parity-tests-8
        COMMAND es-rust-launch-parity-tests retroarch)
    add_test(NAME es-rust-launch-parity-tests-9
        COMMAND es-rust-launch-parity-tests libretro)

    add_executable(es-rust-launcher-bezel-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/launcher_bezel_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/Command.cpp
        ${CMAKE_SOURCE_DIR}/es-launcher/src/Settings.cpp)
    target_include_directories(es-rust-launcher-bezel-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-launcher/include ${CMAKE_SOURCE_DIR}/es-launcher/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-launcher-bezel-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-launcher-bezel-parity-tests COMMAND es-rust-launcher-bezel-parity-tests)

    add_executable(es-rust-json-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/json_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValue.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValueEdit.cpp)
    target_include_directories(es-rust-json-parity-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src ${RAPIDJSON_INCLUDE_DIRS})
    target_link_libraries(es-rust-json-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-json-parity-tests COMMAND es-rust-json-parity-tests)

    add_executable(es-rust-steam-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/steam_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Genres.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldSteamRules.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/SteamGridDBData.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/SteamGridDBImages.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/SteamStoreData.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/SteamStoreGenres.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/SteamStoreMedia.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/SteamStoreSearch.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/SteamTitle.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/scrapers/SteamGridDBData.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/scrapers/SteamStoreData.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-steam-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external ${RAPIDJSON_INCLUDE_DIRS})
    target_link_libraries(es-rust-steam-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-steam-parity-tests COMMAND es-rust-steam-parity-tests)

    add_executable(es-rust-scraper-key-format-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scraper_key_format_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldScraperKeyFormat.cpp)
    target_include_directories(es-rust-scraper-key-format-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-scraper-key-format-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-scraper-key-format-parity-tests COMMAND es-rust-scraper-key-format-parity-tests)

    add_executable(es-rust-scraper-flow-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scraper_flow_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldScraperFlow.cpp)
    target_include_directories(es-rust-scraper-flow-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-scraper-flow-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-scraper-flow-parity-tests COMMAND es-rust-scraper-flow-parity-tests)

    add_executable(es-rust-scraper-rules-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scraper_rules_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldScraperKind.cpp)
    target_include_directories(es-rust-scraper-rules-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-scraper-rules-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-scraper-rules-parity-tests COMMAND es-rust-scraper-rules-parity-tests)

    add_executable(es-rust-games-db-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/games_db_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Genres.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/GamesDB.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldGamesDBRules.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/scrapers/GamesDBData.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-games-db-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external ${RAPIDJSON_INCLUDE_DIRS})
    target_link_libraries(es-rust-games-db-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-games-db-parity-tests COMMAND es-rust-games-db-parity-tests)

    add_executable(es-rust-hfs-db-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/hfs_db_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/HfsDB.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldHfsDBRules.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/scrapers/HfsDBData.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-hfs-db-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${RAPIDJSON_INCLUDE_DIRS})
    target_link_libraries(es-rust-hfs-db-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-hfs-db-parity-tests COMMAND es-rust-hfs-db-parity-tests)

    add_executable(es-rust-arcade-db-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/arcade_db_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/ArcadeDB.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Genres.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldArcadeDBRules.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/scrapers/ArcadeDBData.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-arcade-db-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external ${RAPIDJSON_INCLUDE_DIRS})
    target_link_libraries(es-rust-arcade-db-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-arcade-db-parity-tests COMMAND es-rust-arcade-db-parity-tests)

    add_executable(es-rust-igdb-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/igdb_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/IGDB.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldIgdbRules.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/scrapers/IGDBData.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-igdb-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${RAPIDJSON_INCLUDE_DIRS})
    target_link_libraries(es-rust-igdb-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-igdb-parity-tests COMMAND es-rust-igdb-parity-tests)

    add_executable(es-rust-achievements-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/achievements_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Achievements.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/RetroAchievementsData.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/RetroAchievementsDataSummary.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValue.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValueEdit.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilNumbers.cpp)
    target_include_directories(es-rust-achievements-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${RAPIDJSON_INCLUDE_DIRS})
    target_link_libraries(es-rust-achievements-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-achievements-parity-tests COMMAND es-rust-achievements-parity-tests)

    # The rules of Batocera (PS3, Switch) are built whatever the target
    add_executable(es-rust-romm-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RommJson.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RommPackages.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RommParts.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RommPlatforms.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RommPlatformsData.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RommRecord.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RommText.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0/romm/RommJson.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0/romm/RommPlatforms.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0/romm/RommSyncData.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0/romm/RommSyncRecord.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/romm/RommUrl.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValue.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValueEdit.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-romm-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0 ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${RAPIDJSON_INCLUDE_DIRS})
    target_compile_definitions(es-rust-romm-parity-tests PRIVATE BATOCERA)
    target_link_libraries(es-rust-romm-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-romm-parity-tests COMMAND es-rust-romm-parity-tests)

    add_executable(es-rust-romm-lists-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_lists_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0/romm/RommCollectionsData.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0/romm/RommFirmwareList.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0/romm/RommJson.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValue.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValueEdit.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-romm-lists-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0 ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-romm-lists-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-romm-lists-parity-tests COMMAND es-rust-romm-lists-parity-tests)

    add_executable(es-rust-romm-config-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_config_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/romm/RommMedia.cpp)
    target_include_directories(es-rust-romm-config-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-romm-config-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-romm-config-parity-tests COMMAND es-rust-romm-config-parity-tests)

    add_executable(es-rust-romm-saves-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_saves_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RommBiosData.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/RommSaves.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0/romm/RommBiosData.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-romm-saves-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-romm-saves-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-romm-saves-parity-tests COMMAND es-rust-romm-saves-parity-tests)

    add_executable(es-rust-game-scan-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_scan_parity_tests.cpp)
    target_include_directories(es-rust-game-scan-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-game-scan-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-scan-parity-tests COMMAND es-rust-game-scan-parity-tests)

    add_executable(es-rust-game-tree-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_tree_parity_tests.cpp)
    target_include_directories(es-rust-game-tree-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-game-tree-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-tree-parity-tests COMMAND es-rust-game-tree-parity-tests)

    add_executable(es-rust-game-medias-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_medias_parity_tests.cpp)
    target_include_directories(es-rust-game-medias-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-game-medias-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-medias-parity-tests COMMAND es-rust-game-medias-parity-tests)

    add_executable(es-rust-pad-to-key-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/pad_to_key_parity_tests.cpp)
    target_include_directories(es-rust-pad-to-key-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-pad-to-key-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-pad-to-key-parity-tests COMMAND es-rust-pad-to-key-parity-tests)

    add_executable(es-rust-file-paths-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/file_paths_parity_tests.cpp)
    target_include_directories(es-rust-file-paths-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-file-paths-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-file-paths-parity-tests COMMAND es-rust-file-paths-parity-tests)

    add_executable(es-rust-file-properties-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/file_properties_parity_tests.cpp)
    target_include_directories(es-rust-file-properties-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-file-properties-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-file-properties-parity-tests COMMAND es-rust-file-properties-parity-tests)

    add_executable(es-rust-game-properties-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_properties_parity_tests.cpp)
    target_include_directories(es-rust-game-properties-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-game-properties-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-properties-parity-tests COMMAND es-rust-game-properties-parity-tests)

    add_executable(es-rust-system-data-properties-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/system_data_properties_parity_tests.cpp)
    target_include_directories(es-rust-system-data-properties-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-system-data-properties-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-system-data-properties-parity-tests COMMAND es-rust-system-data-properties-parity-tests)

    add_executable(es-rust-system-groups-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/system_groups_parity_tests.cpp)
    target_include_directories(es-rust-system-groups-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-system-groups-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-system-groups-parity-tests COMMAND es-rust-system-groups-parity-tests)

    add_executable(es-rust-names-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/names_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/StateNames.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-names-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-names-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-names-parity-tests COMMAND es-rust-names-parity-tests)

    add_executable(es-rust-search-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/search_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Search.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-search-parity-tests PRIVATE ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-search-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-search-parity-tests COMMAND es-rust-search-parity-tests)

    file(GLOB ES_JSON ${CMAKE_SOURCE_DIR}/es-core/src/utils/Json*.cpp)
    add_executable(es-rust-services-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/services_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldHttpFileAccess.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldServices.cpp
        ${CMAKE_SOURCE_DIR}/es-app/tests/services/HttpFileAccess.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/utils/WaylandUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/system/SystemServicesAnswers.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/system/SystemServicesAudio.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/system/SystemServicesBluetooth.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/system/SystemServicesKeyboard.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/system/SystemServicesTime.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/system/SystemServicesWifi.cpp
        ${ES_JSON}
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-services-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/es-app/tests)
    target_link_libraries(es-rust-services-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-services-parity-tests COMMAND es-rust-services-parity-tests)

    add_executable(es-rust-http-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/http_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldHttpReq.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/HttpReq.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/Paths.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsHost.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsSystem.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsLookup.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-http-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CURL_INCLUDE_DIR} ${CMAKE_SOURCE_DIR}/es-app/tests)
    target_link_libraries(es-rust-http-parity-tests PRIVATE es-rust SDL3::SDL3)
    add_test(NAME es-rust-http-parity-tests COMMAND es-rust-http-parity-tests)

    add_executable(es-rust-scraper-requests-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scraper_requests_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldScraperRequests.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/scrapers/ScraperHttpRequest.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/scrapers/ScraperImageDownload.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/scrapers/ScraperImageFinish.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/Paths.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsHost.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsSystem.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsLookup.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-scraper-requests-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-scraper-requests-parity-tests PRIVATE es-rust SDL3::SDL3)
    add_test(NAME es-rust-scraper-requests-parity-tests COMMAND es-rust-scraper-requests-parity-tests)

    add_executable(es-rust-romm-client-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_client_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldRommClient.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0/romm/RommJson.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/romm/RommAuth.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/romm/RommClient.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/romm/RommConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/romm/RommUrl.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/HttpReq.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/Paths.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsHost.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsSystem.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValue.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValueEdit.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsLookup.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL})
    # ApiKeys.h, that is generated
    target_include_directories(es-rust-romm-client-parity-tests PRIVATE ${CMAKE_BINARY_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/romm-v4.0.0)   # the last one: only for RommJson.h
    target_link_libraries(es-rust-romm-client-parity-tests PRIVATE es-rust SDL3::SDL3)
    add_test(NAME es-rust-romm-client-parity-tests COMMAND es-rust-romm-client-parity-tests)

    add_executable(es-rust-bezel-project-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/bezel_project_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/BezelProjectList.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/Paths.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsHost.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsSystem.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsLookup.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemFileIO.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemHash.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-bezel-project-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/tests ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-bezel-project-parity-tests PRIVATE es-rust SDL3::SDL3)
    add_test(NAME es-rust-bezel-project-parity-tests COMMAND es-rust-bezel-project-parity-tests)

    add_executable(es-rust-web-server-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/web_server_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldWebServer.cpp
        ${CMAKE_SOURCE_DIR}/es-app/tests/services/HttpFileAccess.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/Paths.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsHost.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsSystem.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/PathsLookup.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemArchive.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemCache.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemDirectory.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemPath.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemRelative.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/FileSystemStat.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-web-server-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-app/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-web-server-parity-tests PRIVATE es-rust SDL3::SDL3)
    add_test(NAME es-rust-web-server-parity-tests COMMAND es-rust-web-server-parity-tests)

    add_executable(es-rust-web-games-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/web_games_parity_tests.cpp
        ${ES_JSON}
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-web-games-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-web-games-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-web-games-parity-tests COMMAND es-rust-web-games-parity-tests)

    add_executable(es-rust-files-json-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/files_json_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldCatalog.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldKeyboard.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldRelease.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldKeys.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/KeyboardMappingLoad.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/KeyboardMappingQuery.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/KeyboardMappingSave.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/KeyboardMappingViews.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/catalog/EmulatorCatalog.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/updates/Release.cpp
        ${ES_JSON}
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-files-json-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-app/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${RAPIDJSON_INCLUDE_DIRS})
    target_link_libraries(es-rust-files-json-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-files-json-parity-tests COMMAND es-rust-files-json-parity-tests)

    add_executable(es-rust-downloads-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/downloads_parity_tests.cpp
        ${ES_JSON}
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-downloads-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-downloads-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-downloads-parity-tests COMMAND es-rust-downloads-parity-tests)

    add_executable(es-rust-arcade-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/arcade_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/MameNames.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-arcade-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-arcade-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-arcade-parity-tests
        COMMAND es-rust-arcade-parity-tests ${CMAKE_SOURCE_DIR}/resources)

    add_executable(es-rust-song-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/song_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/SongTitle.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-song-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-song-parity-tests PRIVATE es-rust id3v2lib)
    add_test(NAME es-rust-song-parity-tests COMMAND es-rust-song-parity-tests)

    add_executable(es-rust-language-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/language_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/LangParser.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-language-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-language-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-language-parity-tests COMMAND es-rust-language-parity-tests)

    add_executable(es-rust-screen-scraper-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/screen_scraper_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Genres.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldScreenScraperRules.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/ScreenScraper.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-screen-scraper-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-screen-scraper-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-screen-scraper-parity-tests COMMAND es-rust-screen-scraper-parity-tests)

    add_executable(es-rust-genre-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/genre_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/Genres.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-genre-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-genre-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-genre-parity-tests
        COMMAND es-rust-genre-parity-tests ${CMAKE_SOURCE_DIR}/resources/genres.xml)

    add_executable(es-rust-settings-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/settings_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldSettings.cpp)
    target_include_directories(es-rust-settings-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-settings-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-settings-parity-tests COMMAND es-rust-settings-parity-tests)

    add_executable(es-rust-xml-tree-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/xml_tree_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp)
    target_include_directories(es-rust-xml-tree-parity-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-xml-tree-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-xml-tree-parity-tests COMMAND es-rust-xml-tree-parity-tests)

    add_executable(es-rust-pad-files-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/pad_files_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-pad-files-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-pad-files-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-pad-files-parity-tests COMMAND es-rust-pad-files-parity-tests)

    add_executable(es-rust-emulator-features-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/emulator_features_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldCustomFeatures.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/CustomFeatures.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/CustomFeaturesHost.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/CustomFeaturesFiles.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/CustomFeaturesLoader.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/CustomFeaturesResult.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/EmulatorFeatures.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-emulator-features-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-emulator-features-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-emulator-features-parity-tests
        COMMAND es-rust-emulator-features-parity-tests ${CMAKE_SOURCE_DIR}/features/es_features.cfg)

    add_executable(es-rust-state-layouts-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/state_layouts_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldSaveStates.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/SaveStateConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/SaveStateLayouts.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-state-layouts-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-state-layouts-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-state-layouts-parity-tests COMMAND es-rust-state-layouts-parity-tests)

    add_executable(es-rust-platforms-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/platforms_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldPlatforms.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/PlatformId.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-platforms-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-platforms-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-platforms-parity-tests COMMAND es-rust-platforms-parity-tests)

    add_executable(es-rust-romm-media-cache-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_media_cache_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldMediaCache.cpp)
    target_include_directories(es-rust-romm-media-cache-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-romm-media-cache-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-romm-media-cache-parity-tests COMMAND es-rust-romm-media-cache-parity-tests)

    add_executable(es-rust-romm-media-rules-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_media_cache_rules_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldMediaCacheRules.cpp)
    target_include_directories(es-rust-romm-media-rules-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-romm-media-rules-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-romm-media-rules-parity-tests COMMAND es-rust-romm-media-rules-parity-tests)

    add_executable(es-rust-system-config-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/system_config_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/CatalogSystemConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/catalog/CatalogSystemConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-system-config-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-system-config-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-system-config-parity-tests COMMAND es-rust-system-config-parity-tests)

    add_executable(es-rust-systems-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/systems_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/SystemConfigFile.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/SystemConfigMerge.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp)
    target_include_directories(es-rust-systems-parity-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-systems-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-systems-parity-tests COMMAND es-rust-systems-parity-tests)
    add_executable(es-rust-metadata-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/metadata_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldMetaData.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaData.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataImport.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataTables.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataXml.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_FILE_SYSTEM} ${ES_STRINGUTIL})
    target_include_directories(es-rust-metadata-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-metadata-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-metadata-parity-tests COMMAND es-rust-metadata-parity-tests)

    add_executable(es-rust-game-name-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_name_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaData.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataImport.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataTables.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataXml.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_FILE_SYSTEM} ${ES_STRINGUTIL})
    target_include_directories(es-rust-game-name-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-game-name-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-name-parity-tests COMMAND es-rust-game-name-parity-tests)

    add_executable(es-rust-game-order-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_order_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaData.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataImport.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataTables.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataXml.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_FILE_SYSTEM} ${ES_STRINGUTIL})
    target_include_directories(es-rust-game-order-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-game-order-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-order-parity-tests COMMAND es-rust-game-order-parity-tests)

    add_executable(es-rust-game-views-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_views_parity_tests.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-game-views-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-game-views-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-views-parity-tests COMMAND es-rust-game-views-parity-tests)

    add_executable(es-rust-game-filters-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_filters_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldFilters.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaData.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataImport.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataTables.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataXml.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_FILE_SYSTEM} ${ES_STRINGUTIL})
    target_include_directories(es-rust-game-filters-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_compile_definitions(es-rust-game-filters-parity-tests PRIVATE
        ES_GENRES_FILE="${CMAKE_SOURCE_DIR}/resources/genres.xml")
    target_link_libraries(es-rust-game-filters-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-filters-parity-tests COMMAND es-rust-game-filters-parity-tests)

    add_executable(es-rust-collection-systems-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/collection_systems_parity_tests.cpp)
    target_include_directories(es-rust-collection-systems-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-collection-systems-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-collection-systems-parity-tests COMMAND es-rust-collection-systems-parity-tests)

    add_executable(es-rust-collections-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/collections_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldFilters.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaData.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataImport.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataTables.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataXml.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_FILE_SYSTEM} ${ES_STRINGUTIL})
    target_include_directories(es-rust-collections-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_compile_definitions(es-rust-collections-parity-tests PRIVATE
        ES_GENRES_FILE="${CMAKE_SOURCE_DIR}/resources/genres.xml")
    target_link_libraries(es-rust-collections-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-collections-parity-tests COMMAND es-rust-collections-parity-tests)

    add_executable(es-rust-game-versions-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_versions_parity_tests.cpp)
    target_include_directories(es-rust-game-versions-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-game-versions-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-game-versions-parity-tests COMMAND es-rust-game-versions-parity-tests)

    add_executable(es-rust-system-list-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/system_list_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-system-list-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-system-list-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-system-list-parity-tests COMMAND es-rust-system-list-parity-tests
        ${CMAKE_SOURCE_DIR}/config/es_systems.cfg ${CMAKE_SOURCE_DIR}/config/es_systems_emulators.cfg
        ${CMAKE_SOURCE_DIR}/config/es_systems_ports.cfg)

    add_executable(es-rust-states-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/states_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/SaveStateConfig.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/SaveStateConfigMatch.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/SaveStateLayouts.cpp)
    target_include_directories(es-rust-states-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-states-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-states-parity-tests COMMAND es-rust-states-parity-tests)

    add_executable(es-rust-gamelist-load-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/gamelist_load_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp)
    target_include_directories(es-rust-gamelist-load-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-gamelist-load-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-gamelist-load-parity-tests COMMAND es-rust-gamelist-load-parity-tests)

    add_executable(es-rust-gamelist-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/gamelist_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaData.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataImport.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataTables.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/MetaDataXml.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_FILE_SYSTEM} ${ES_STRINGUTIL})
    target_include_directories(es-rust-gamelist-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-gamelist-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-gamelist-parity-tests COMMAND es-rust-gamelist-parity-tests)

    add_executable(es-rust-pictures-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/pictures_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp)
    target_include_directories(es-rust-pictures-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-pictures-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-pictures-parity-tests COMMAND es-rust-pictures-parity-tests)

    add_executable(es-rust-emulator-choice-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/emulator_choice_parity_tests.cpp)
    target_include_directories(es-rust-emulator-choice-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-emulator-choice-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-emulator-choice-parity-tests COMMAND es-rust-emulator-choice-parity-tests)

    add_executable(es-rust-keyboard-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/keyboard_parity_tests.cpp)
    target_include_directories(es-rust-keyboard-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-keyboard-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-keyboard-parity-tests
        COMMAND es-rust-keyboard-parity-tests ${CMAKE_SOURCE_DIR}/resources/kblayout.svg)

    add_executable(es-rust-achievements-window-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/achievements_window_parity_tests.cpp)
    target_include_directories(es-rust-achievements-window-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-achievements-window-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-achievements-window-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-achievements-window-parity-tests COMMAND es-rust-achievements-window-parity-tests)

    add_executable(es-rust-achievements-page-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/achievements_page_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/StringUtilNumbers.cpp)
    target_include_directories(es-rust-achievements-page-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-achievements-page-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-achievements-page-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-achievements-page-parity-tests COMMAND es-rust-achievements-page-parity-tests)

    add_executable(es-rust-online-pages-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/online_pages_parity_tests.cpp)
    target_include_directories(es-rust-online-pages-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-online-pages-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-online-pages-parity-tests COMMAND es-rust-online-pages-parity-tests)

    add_executable(es-rust-online-versus-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/online_versus_parity_tests.cpp)
    target_include_directories(es-rust-online-versus-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-online-versus-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-online-versus-parity-tests COMMAND es-rust-online-versus-parity-tests)

    add_executable(es-rust-playlist-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/playlist_parity_tests.cpp)
    target_include_directories(es-rust-playlist-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-playlist-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-playlist-parity-tests COMMAND es-rust-playlist-parity-tests)

    add_executable(es-rust-status-bars-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/status_bars_parity_tests.cpp)
    target_include_directories(es-rust-status-bars-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-status-bars-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-status-bars-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-status-bars-parity-tests COMMAND es-rust-status-bars-parity-tests)

    add_executable(es-rust-carousel-component-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/carousel_component_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-carousel-component-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-carousel-component-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-carousel-component-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-carousel-component-parity-tests COMMAND es-rust-carousel-component-parity-tests)

    add_executable(es-rust-carousel-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/carousel_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-carousel-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-carousel-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-carousel-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-carousel-parity-tests COMMAND es-rust-carousel-parity-tests)

    add_executable(es-rust-render-demo-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/render_demo_parity_tests.cpp)
    target_include_directories(es-rust-render-demo-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-render-demo-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-render-demo-parity-tests COMMAND es-rust-render-demo-parity-tests)

    add_executable(es-rust-arguments-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/arguments_parity_tests.cpp)
    target_include_directories(es-rust-arguments-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-arguments-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-arguments-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-arguments-parity-tests COMMAND es-rust-arguments-parity-tests)

    add_executable(es-rust-system-extras-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/system_extras_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-system-extras-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-system-extras-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-system-extras-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-system-extras-parity-tests COMMAND es-rust-system-extras-parity-tests)

    add_executable(es-rust-menu-layout-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/menu_layout_parity_tests.cpp)
    target_include_directories(es-rust-menu-layout-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-menu-layout-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-menu-layout-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-menu-layout-parity-tests COMMAND es-rust-menu-layout-parity-tests)

    add_executable(es-rust-theme-files-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/theme_files_parity_tests.cpp)
    target_include_directories(es-rust-theme-files-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-theme-files-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-theme-files-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-theme-files-parity-tests COMMAND es-rust-theme-files-parity-tests)

    add_executable(es-rust-feature-rows-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/feature_rows_parity_tests.cpp)
    target_include_directories(es-rust-feature-rows-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-feature-rows-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-feature-rows-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-feature-rows-parity-tests COMMAND es-rust-feature-rows-parity-tests)

    add_executable(es-rust-msg-box-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/msg_box_parity_tests.cpp)
    target_include_directories(es-rust-msg-box-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-msg-box-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-msg-box-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-msg-box-parity-tests COMMAND es-rust-msg-box-parity-tests)

    add_executable(es-rust-typing-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/typing_parity_tests.cpp)
    target_include_directories(es-rust-typing-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-typing-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-typing-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-typing-parity-tests COMMAND es-rust-typing-parity-tests)

    add_executable(es-rust-text-field-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/text_field_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2i.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-text-field-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-text-field-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-text-field-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-text-field-parity-tests COMMAND es-rust-text-field-parity-tests)

    add_executable(es-rust-text-popup-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/text_popup_parity_tests.cpp)
    target_include_directories(es-rust-text-popup-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-text-popup-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-text-popup-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-text-popup-parity-tests COMMAND es-rust-text-popup-parity-tests)

    add_executable(es-rust-menu-choices-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/menu_choices_parity_tests.cpp)
    target_include_directories(es-rust-menu-choices-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-menu-choices-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-menu-choices-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-menu-choices-parity-tests COMMAND es-rust-menu-choices-parity-tests)

    add_executable(es-rust-scraper-page-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/scraper_page_parity_tests.cpp)
    target_include_directories(es-rust-scraper-page-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src ${CMAKE_CURRENT_SOURCE_DIR}/../es-app/src)
    target_link_libraries(es-rust-scraper-page-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-scraper-page-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-scraper-page-parity-tests COMMAND es-rust-scraper-page-parity-tests)

    add_executable(es-rust-romm-page-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_page_parity_tests.cpp)
    target_include_directories(es-rust-romm-page-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src ${CMAKE_CURRENT_SOURCE_DIR}/../es-app/src)
    target_link_libraries(es-rust-romm-page-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-romm-page-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-romm-page-parity-tests COMMAND es-rust-romm-page-parity-tests)

    add_executable(es-rust-romm-pages-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_pages_parity_tests.cpp)
    target_include_directories(es-rust-romm-pages-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-romm-pages-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-romm-pages-parity-tests COMMAND es-rust-romm-pages-parity-tests)

    add_executable(es-rust-small-windows-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/small_windows_parity_tests.cpp)
    target_include_directories(es-rust-small-windows-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src ${CMAKE_CURRENT_SOURCE_DIR}/../es-app/src)
    target_link_libraries(es-rust-small-windows-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-small-windows-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-small-windows-parity-tests COMMAND es-rust-small-windows-parity-tests)

    add_executable(es-rust-keys-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/keys_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldKeyEditor.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/KeyboardMappingQuery.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/KeyboardMappingUpdate.cpp
        ${CMAKE_SOURCE_DIR}/es-app/src/KeyboardMappingViews.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-keys-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-keys-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-keys-parity-tests COMMAND es-rust-keys-parity-tests)

    add_executable(es-rust-netplay-lobby-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/netplay_lobby_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldNetplayLobby.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValue.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValueEdit.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-netplay-lobby-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-netplay-lobby-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-netplay-lobby-parity-tests COMMAND es-rust-netplay-lobby-parity-tests)

    add_executable(es-rust-netplay-page-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/netplay_page_parity_tests.cpp)
    target_include_directories(es-rust-netplay-page-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-netplay-page-parity-tests PRIVATE es-rust pugixml)
    add_test(NAME es-rust-netplay-page-parity-tests COMMAND es-rust-netplay-page-parity-tests)

    add_executable(es-rust-installer-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/installer_parity_tests.cpp)
    target_include_directories(es-rust-installer-parity-tests PRIVATE ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-installer-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-installer-parity-tests COMMAND es-rust-installer-parity-tests)

    # The tools of the desktop and /proc are those of Linux
    if(NOT WIN32)
        add_executable(es-rust-control-center-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/control_center_parity_tests.cpp)
        target_include_directories(es-rust-control-center-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
            ${CMAKE_SOURCE_DIR}/es-core/src)
        target_link_libraries(es-rust-control-center-parity-tests PRIVATE es-rust)
        add_test(NAME es-rust-control-center-parity-tests COMMAND es-rust-control-center-parity-tests)

        add_executable(es-rust-game-processes-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_processes_parity_tests.cpp)
        target_include_directories(es-rust-game-processes-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
            ${CMAKE_SOURCE_DIR}/es-core/src)
        target_link_libraries(es-rust-game-processes-parity-tests PRIVATE es-rust)
        add_test(NAME es-rust-game-processes-parity-tests COMMAND es-rust-game-processes-parity-tests)
    endif()

    add_executable(es-rust-launch-command-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/launch_command_parity_tests.cpp)
    target_include_directories(es-rust-launch-command-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-launch-command-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-launch-command-parity-tests COMMAND es-rust-launch-command-parity-tests)

    add_executable(es-rust-collections-page-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/collections_page_parity_tests.cpp)
    target_include_directories(es-rust-collections-page-parity-tests PRIVATE ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-collections-page-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-collections-page-parity-tests COMMAND es-rust-collections-page-parity-tests)

    add_executable(es-rust-state-tiles-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/state_tiles_parity_tests.cpp)
    target_include_directories(es-rust-state-tiles-parity-tests PRIVATE ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-state-tiles-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-state-tiles-parity-tests COMMAND es-rust-state-tiles-parity-tests)

    add_executable(es-rust-led-brightness-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/led_brightness_parity_tests.cpp)
    target_include_directories(es-rust-led-brightness-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-led-brightness-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-led-brightness-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-led-brightness-parity-tests COMMAND es-rust-led-brightness-parity-tests)

    add_executable(es-rust-disc-files-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/disc_files_parity_tests.cpp)
    target_include_directories(es-rust-disc-files-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_CURRENT_SOURCE_DIR}/../es-core/src)
    target_link_libraries(es-rust-disc-files-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-disc-files-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-disc-files-parity-tests COMMAND es-rust-disc-files-parity-tests)

    add_executable(es-rust-grid-tile-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/grid_tile_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-grid-tile-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-grid-tile-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-grid-tile-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-grid-tile-parity-tests COMMAND es-rust-grid-tile-parity-tests)

    add_executable(es-rust-panel-drawing-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/panel_drawing_parity_tests.cpp)
    target_include_directories(es-rust-panel-drawing-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-panel-drawing-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-panel-drawing-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-panel-drawing-parity-tests COMMAND es-rust-panel-drawing-parity-tests)

    add_executable(es-rust-side-panel-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/side_panel_parity_tests.cpp)
    target_include_directories(es-rust-side-panel-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-side-panel-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-side-panel-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-side-panel-parity-tests COMMAND es-rust-side-panel-parity-tests)

    add_executable(es-rust-viewers-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/viewers_parity_tests.cpp)
    target_include_directories(es-rust-viewers-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-viewers-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-viewers-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-viewers-parity-tests COMMAND es-rust-viewers-parity-tests)

    add_executable(es-rust-video-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/video_parity_tests.cpp)
    target_include_directories(es-rust-video-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-video-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-video-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-video-parity-tests COMMAND es-rust-video-parity-tests)

    add_executable(es-rust-game-details-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/game_details_parity_tests.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-game-details-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-game-details-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-game-details-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-game-details-parity-tests COMMAND es-rust-game-details-parity-tests)

    add_executable(es-rust-details-motion-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/details_motion_parity_tests.cpp)
    target_include_directories(es-rust-details-motion-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-details-motion-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-details-motion-parity-tests COMMAND es-rust-details-motion-parity-tests)

    add_executable(es-rust-list-actions-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/list_actions_parity_tests.cpp)
    target_include_directories(es-rust-list-actions-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-list-actions-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-list-actions-parity-tests COMMAND es-rust-list-actions-parity-tests)

    # The fonts, with the libraries that read them
    file(GLOB ES_MATH ${CMAKE_SOURCE_DIR}/es-core/src/math/*.cpp)
    add_executable(es-rust-fonts-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/fonts_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/resources/FontLibrary.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/resources/FontJoin.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/resources/FontOrder.cpp
        ${ES_MATH} ${ES_STRINGUTIL})
    target_include_directories(es-rust-fonts-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src ${FRIBIDI_INCLUDE_DIRS} ${HARFBUZZ_INCLUDE_DIRS})
    target_compile_definitions(es-rust-fonts-parity-tests PRIVATE ES_RESOURCES="${CMAKE_SOURCE_DIR}/resources")
    target_link_libraries(es-rust-fonts-parity-tests PRIVATE es-rust Freetype::Freetype
        ${FRIBIDI_LINK_LIBRARIES} ${HARFBUZZ_LINK_LIBRARIES})
    target_compile_options(es-rust-fonts-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-fonts-parity-tests COMMAND es-rust-fonts-parity-tests)

    # gl_card.h has functions with the names of OpenGL: no library that uses the real ones here
    add_executable(es-rust-gl-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/gl_parity_tests.cpp)
    target_include_directories(es-rust-gl-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-gl-parity-tests PRIVATE es-rust SDL3::Headers)
    target_compile_options(es-rust-gl-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-gl-parity-tests COMMAND es-rust-gl-parity-tests)

    add_executable(es-rust-frames-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/frames_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldFrames.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp)
    target_include_directories(es-rust-frames-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-frames-parity-tests PRIVATE es-rust SDL3::Headers)
    target_compile_options(es-rust-frames-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-frames-parity-tests COMMAND es-rust-frames-parity-tests)

    # The real nanosvg, but not the rest of ES
    add_executable(es-rust-texture-store-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/texture_store_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp)
    target_include_directories(es-rust-texture-store-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-texture-store-parity-tests PRIVATE es-rust nanosvg)
    add_test(NAME es-rust-texture-store-parity-tests COMMAND es-rust-texture-store-parity-tests)

    add_executable(es-rust-shared-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/shared_parity_tests.cpp)
    target_include_directories(es-rust-shared-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-shared-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-shared-parity-tests COMMAND es-rust-shared-parity-tests)

    add_executable(es-rust-animation-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/animation_parity_tests.cpp)
    target_include_directories(es-rust-animation-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-animation-parity-tests PRIVATE es-rust)
    # The same decimals on ARM, where GCC would join a product and a sum
    target_compile_options(es-rust-animation-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-animation-parity-tests COMMAND es-rust-animation-parity-tests)

    add_executable(es-rust-display-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/display_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-display-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-display-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-display-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-display-parity-tests COMMAND es-rust-display-parity-tests)

    add_executable(es-rust-geometry-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/geometry_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-geometry-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-geometry-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-geometry-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-geometry-parity-tests COMMAND es-rust-geometry-parity-tests)

    add_executable(es-rust-text-box-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/text_box_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-text-box-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-text-box-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-text-box-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-text-box-parity-tests COMMAND es-rust-text-box-parity-tests)

    add_executable(es-rust-menus-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/menus_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-menus-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-menus-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-menus-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-menus-parity-tests COMMAND es-rust-menus-parity-tests)

    add_executable(es-rust-menu-strip-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/menu_strip_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-menu-strip-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-menu-strip-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-menu-strip-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-menu-strip-parity-tests COMMAND es-rust-menu-strip-parity-tests)

    add_executable(es-rust-text-list-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/text_list_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-text-list-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-text-list-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-text-list-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-text-list-parity-tests COMMAND es-rust-text-list-parity-tests)

    add_executable(es-rust-view-stage-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/view_stage_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/animations/AnimationController.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-view-stage-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-view-stage-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-view-stage-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-view-stage-parity-tests COMMAND es-rust-view-stage-parity-tests)

    add_executable(es-rust-system-view-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/system_view_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/animations/AnimationController.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-system-view-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-system-view-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-system-view-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-system-view-parity-tests COMMAND es-rust-system-view-parity-tests)

    add_executable(es-rust-grid-groups-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/grid_groups_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-grid-groups-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-grid-groups-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-grid-groups-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-grid-groups-parity-tests COMMAND es-rust-grid-groups-parity-tests)

    add_executable(es-rust-grid-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/grid_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-grid-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-grid-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-grid-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-grid-parity-tests COMMAND es-rust-grid-parity-tests)

    add_executable(es-rust-lists-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/lists_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-lists-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-lists-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-lists-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-lists-parity-tests COMMAND es-rust-lists-parity-tests)

    add_executable(es-rust-controls-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/controls_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-controls-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-controls-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-controls-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-controls-parity-tests COMMAND es-rust-controls-parity-tests)

    add_executable(es-rust-menu-controls-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/menu_controls_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-menu-controls-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-menu-controls-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-menu-controls-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-menu-controls-parity-tests COMMAND es-rust-menu-controls-parity-tests)

    add_executable(es-rust-help-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/help_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-help-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-help-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-help-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-help-parity-tests COMMAND es-rust-help-parity-tests)

    add_executable(es-rust-busy-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/busy_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-busy-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-busy-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-busy-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-busy-parity-tests COMMAND es-rust-busy-parity-tests)

    add_executable(es-rust-notification-boxes-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/notification_boxes_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-notification-boxes-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-notification-boxes-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-notification-boxes-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-notification-boxes-parity-tests COMMAND es-rust-notification-boxes-parity-tests)

    add_executable(es-rust-qr-code-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/qr_code_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/qrcodegen.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-qr-code-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-qr-code-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-qr-code-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-qr-code-parity-tests COMMAND es-rust-qr-code-parity-tests)

    add_executable(es-rust-activity-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/activity_parity_tests.cpp)
    target_include_directories(es-rust-activity-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-activity-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-activity-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-activity-parity-tests COMMAND es-rust-activity-parity-tests)

    add_executable(es-rust-clock-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/clock_parity_tests.cpp)
    target_include_directories(es-rust-clock-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-clock-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-clock-parity-tests COMMAND es-rust-clock-parity-tests)

    add_executable(es-rust-web-image-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/web_image_parity_tests.cpp)
    target_include_directories(es-rust-web-image-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-web-image-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-web-image-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-web-image-parity-tests COMMAND es-rust-web-image-parity-tests)

    add_executable(es-rust-post-process-shader-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/post_process_shader_parity_tests.cpp)
    target_include_directories(es-rust-post-process-shader-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-post-process-shader-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-post-process-shader-parity-tests COMMAND es-rust-post-process-shader-parity-tests)

    add_executable(es-rust-date-time-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/date_time_parity_tests.cpp)
    target_include_directories(es-rust-date-time-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-date-time-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-date-time-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-date-time-parity-tests COMMAND es-rust-date-time-parity-tests)
    add_executable(es-rust-scrollable-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scrollable_parity_tests.cpp)
    target_include_directories(es-rust-scrollable-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-scrollable-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-scrollable-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-scrollable-parity-tests COMMAND es-rust-scrollable-parity-tests)

    add_executable(es-rust-multi-line-entry-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/multi_line_entry_parity_tests.cpp)
    target_include_directories(es-rust-multi-line-entry-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-multi-line-entry-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-multi-line-entry-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-multi-line-entry-parity-tests COMMAND es-rust-multi-line-entry-parity-tests)
    add_executable(es-rust-detect-device-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/detect_device_parity_tests.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-detect-device-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-detect-device-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-detect-device-parity-tests COMMAND es-rust-detect-device-parity-tests)

    add_executable(es-rust-input-config-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/input_config_parity_tests.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-input-config-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-input-config-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-input-config-parity-tests COMMAND es-rust-input-config-parity-tests)
    add_executable(es-rust-window-notifications-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/window_notifications_parity_tests.cpp)
    target_include_directories(es-rust-window-notifications-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-window-notifications-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-window-notifications-parity-tests COMMAND es-rust-window-notifications-parity-tests)
    add_executable(es-rust-option-list-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/option_list_parity_tests.cpp)
    target_include_directories(es-rust-option-list-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-option-list-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-option-list-parity-tests COMMAND es-rust-option-list-parity-tests)
    add_executable(es-rust-scraper-search-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scraper_search_parity_tests.cpp)
    target_include_directories(es-rust-scraper-search-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-scraper-search-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-scraper-search-parity-tests COMMAND es-rust-scraper-search-parity-tests)

    add_executable(es-rust-status-icons-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/status_icons_parity_tests.cpp)
    target_include_directories(es-rust-status-icons-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-status-icons-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-status-icons-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-status-icons-parity-tests COMMAND es-rust-status-icons-parity-tests)

    add_executable(es-rust-widgets-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/widgets_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-widgets-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-widgets-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-widgets-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-widgets-parity-tests COMMAND es-rust-widgets-parity-tests)

    add_executable(es-rust-scrollbar-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/scrollbar_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-scrollbar-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-scrollbar-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-scrollbar-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-scrollbar-parity-tests COMMAND es-rust-scrollbar-parity-tests)

    add_executable(es-rust-rectangle-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/rectangle_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-rectangle-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-rectangle-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-rectangle-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-rectangle-parity-tests COMMAND es-rust-rectangle-parity-tests)

    add_executable(es-rust-frame-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/frame_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-frame-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-frame-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-frame-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-frame-parity-tests COMMAND es-rust-frame-parity-tests)

    add_executable(es-rust-picture-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/picture_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-picture-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-picture-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-picture-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-picture-parity-tests COMMAND es-rust-picture-parity-tests)

    add_executable(es-rust-label-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/label_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-label-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-label-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-label-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-label-parity-tests COMMAND es-rust-label-parity-tests)

    add_executable(es-rust-film-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/film_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-film-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-film-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-film-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-film-parity-tests COMMAND es-rust-film-parity-tests)

    add_executable(es-rust-component-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/component_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Transform4x4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-component-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-component-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-component-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-component-parity-tests COMMAND es-rust-component-parity-tests)

    add_executable(es-rust-component-tree-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/component_tree_parity_tests.cpp)
    target_include_directories(es-rust-component-tree-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-component-tree-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-component-tree-parity-tests COMMAND es-rust-component-tree-parity-tests)

    add_executable(es-rust-inputs-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/inputs_parity_tests.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-inputs-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-inputs-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-inputs-parity-tests COMMAND es-rust-inputs-parity-tests)

    add_executable(es-rust-notifications-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/notifications_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp)
    target_include_directories(es-rust-notifications-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-notifications-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-notifications-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-notifications-parity-tests COMMAND es-rust-notifications-parity-tests)

    add_executable(es-rust-window-dispatch-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/window_dispatch_parity_tests.cpp)
    target_include_directories(es-rust-window-dispatch-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-window-dispatch-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-window-dispatch-parity-tests COMMAND es-rust-window-dispatch-parity-tests)

    add_executable(es-rust-window-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/window_parity_tests.cpp)
    target_include_directories(es-rust-window-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-window-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-window-parity-tests COMMAND es-rust-window-parity-tests)

    add_executable(es-rust-main-window-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/main_window_parity_tests.cpp)
    target_include_directories(es-rust-main-window-parity-tests PRIVATE ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-main-window-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-main-window-parity-tests COMMAND es-rust-main-window-parity-tests)

    add_executable(es-rust-splash-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/splash_parity_tests.cpp)
    target_include_directories(es-rust-splash-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-splash-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-splash-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-splash-parity-tests COMMAND es-rust-splash-parity-tests)

    add_executable(es-rust-sound-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/sound_parity_tests.cpp)
    target_include_directories(es-rust-sound-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-sound-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-sound-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-sound-parity-tests COMMAND es-rust-sound-parity-tests)

    add_executable(es-rust-music-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/music_parity_tests.cpp)
    target_include_directories(es-rust-music-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-music-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-music-parity-tests COMMAND es-rust-music-parity-tests)

    add_executable(es-rust-led-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/led_parity_tests.cpp)
    target_include_directories(es-rust-led-parity-tests PRIVATE
        ${CMAKE_SOURCE_DIR}/es-app/src ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-led-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-led-parity-tests COMMAND es-rust-led-parity-tests)

    add_executable(es-rust-romm-sync-parity-tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/romm_sync_parity_tests.cpp)
    target_include_directories(es-rust-romm-sync-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-romm-sync-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-romm-sync-parity-tests COMMAND es-rust-romm-sync-parity-tests)

    add_executable(es-rust-window-storage-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/window_storage_parity_tests.cpp)
    target_include_directories(es-rust-window-storage-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-window-storage-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-window-storage-parity-tests COMMAND es-rust-window-storage-parity-tests)

    add_executable(es-rust-paths-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/paths_parity_tests.cpp)
    target_include_directories(es-rust-paths-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-paths-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-paths-parity-tests COMMAND es-rust-paths-parity-tests)

    add_executable(es-rust-theme-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/theme_parity_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldThemeData.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldThemeElement.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldThemeParse.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/reference/OldThemeStoryboard.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/ThemeDataLoad.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/ThemeDataSubset.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/ThemeElement.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/ThemeHost.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/ThemeTree.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/anim/Storyboards.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/HtmlColor.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExpr.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExprMethods.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/MathExprServices.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_FILE_SYSTEM} ${ES_STRINGUTIL})
    target_include_directories(es-rust-theme-parity-tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/tests
        ${CMAKE_SOURCE_DIR}/es-core/src ${CMAKE_SOURCE_DIR}/external)
    target_link_libraries(es-rust-theme-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-theme-parity-tests COMMAND es-rust-theme-parity-tests)

    add_executable(es-rust-core-math-time-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/core_math_time_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Misc.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtil.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/TimeUtilDateTime.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/SystemLocale.cpp)
    target_include_directories(es-rust-core-math-time-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-core-math-time-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-core-math-time-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-core-math-time-parity-tests COMMAND es-rust-core-math-time-parity-tests)

    add_executable(es-rust-core-input-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/core_input_parity_tests.cpp)
    target_include_directories(es-rust-core-input-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-core-input-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-core-input-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-core-input-parity-tests COMMAND es-rust-core-input-parity-tests)

    add_executable(es-rust-resource-manager-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/resource_manager_parity_tests.cpp)
    target_include_directories(es-rust-resource-manager-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-resource-manager-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-resource-manager-parity-tests COMMAND es-rust-resource-manager-parity-tests)

    add_executable(es-rust-core-components-b-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/core_components_b_parity_tests.cpp)
    target_include_directories(es-rust-core-components-b-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-core-components-b-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-core-components-b-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-core-components-b-parity-tests COMMAND es-rust-core-components-b-parity-tests)

    add_executable(es-rust-ui-mode-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_mode_parity_tests.cpp)
    target_include_directories(es-rust-ui-mode-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-ui-mode-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-ui-mode-parity-tests COMMAND es-rust-ui-mode-parity-tests)

    add_executable(es-rust-core-audio-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/core_audio_parity_tests.cpp)
    target_include_directories(es-rust-core-audio-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-core-audio-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-core-audio-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-core-audio-parity-tests COMMAND es-rust-core-audio-parity-tests)

    add_executable(es-rust-screensaver-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/screensaver_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValue.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValueEdit.cpp)
    target_include_directories(es-rust-screensaver-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-screensaver-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-screensaver-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-screensaver-parity-tests COMMAND es-rust-screensaver-parity-tests)

    add_executable(es-rust-core-components-a-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/core_components_a_parity_tests.cpp)
    target_include_directories(es-rust-core-components-a-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-core-components-a-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-core-components-a-parity-tests COMMAND es-rust-core-components-a-parity-tests)

    add_executable(es-rust-core-socle-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/core_socle_parity_tests.cpp)
    target_include_directories(es-rust-core-socle-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-core-socle-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-core-socle-parity-tests COMMAND es-rust-core-socle-parity-tests)

    add_executable(es-rust-theme-menu-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/theme_menu_parity_tests.cpp)
    target_include_directories(es-rust-theme-menu-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-theme-menu-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-theme-menu-parity-tests COMMAND es-rust-theme-menu-parity-tests)

    add_executable(es-rust-theme-view-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/theme_view_parity_tests.cpp)
    target_include_directories(es-rust-theme-view-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-theme-view-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-theme-view-parity-tests COMMAND es-rust-theme-view-parity-tests)

    add_executable(es-rust-app-versus-challenges-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/app_versus_challenges_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValue.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValueEdit.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp)
    target_include_directories(es-rust-app-versus-challenges-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-app-versus-challenges-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-app-versus-challenges-parity-tests COMMAND es-rust-app-versus-challenges-parity-tests)

    add_executable(es-rust-app-features-media-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/app_features_media_parity_tests.cpp)
    target_include_directories(es-rust-app-features-media-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-app-features-media-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-app-features-media-parity-tests COMMAND es-rust-app-features-media-parity-tests)

    add_executable(es-rust-theme-page-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/theme_page_parity_tests.cpp)
    target_include_directories(es-rust-theme-page-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-theme-page-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-theme-page-parity-tests COMMAND es-rust-theme-page-parity-tests)

    add_executable(es-rust-ui-theme-meta-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_theme_meta_parity_tests.cpp)
    target_include_directories(es-rust-ui-theme-meta-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-app/src)
    target_link_libraries(es-rust-ui-theme-meta-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-ui-theme-meta-parity-tests COMMAND es-rust-ui-theme-meta-parity-tests)

    add_executable(es-rust-app-genres-folder-save-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/app_genres_folder_save_parity_tests.cpp)
    target_include_directories(es-rust-app-genres-folder-save-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-app-genres-folder-save-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-app-genres-folder-save-parity-tests COMMAND es-rust-app-genres-folder-save-parity-tests)

    add_executable(es-rust-app-updates-network-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/app_updates_network_parity_tests.cpp)
    target_include_directories(es-rust-app-updates-network-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-app-updates-network-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-app-updates-network-parity-tests PRIVATE -Wall -Wextra)
    add_test(NAME es-rust-app-updates-network-parity-tests COMMAND es-rust-app-updates-network-parity-tests)

    add_executable(es-rust-core-window-helpers-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/core_window_helpers_parity_tests.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector2f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector3f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/math/Vector4f.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValue.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/JsonValueEdit.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/Randomizer.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlDocument.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/XmlNode.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/ZipFile.cpp
        ${CMAKE_SOURCE_DIR}/es-core/src/utils/md5.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-core-window-helpers-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-core-window-helpers-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-core-window-helpers-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-core-window-helpers-parity-tests COMMAND es-rust-core-window-helpers-parity-tests)

    add_executable(es-rust-core-grid-image-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/core_grid_image_parity_tests.cpp)
    target_include_directories(es-rust-core-grid-image-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-core-grid-image-parity-tests PRIVATE es-rust)
    target_compile_options(es-rust-core-grid-image-parity-tests PRIVATE -ffp-contract=off)
    add_test(NAME es-rust-core-grid-image-parity-tests COMMAND es-rust-core-grid-image-parity-tests)

    add_executable(es-rust-app-romm-save-system-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/app_romm_save_system_parity_tests.cpp)
    target_include_directories(es-rust-app-romm-save-system-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-app-romm-save-system-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-app-romm-save-system-parity-tests COMMAND es-rust-app-romm-save-system-parity-tests)

    add_executable(es-rust-app-custom-filters-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/app_custom_filters_parity_tests.cpp)
    target_include_directories(es-rust-app-custom-filters-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-app-custom-filters-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-app-custom-filters-parity-tests COMMAND es-rust-app-custom-filters-parity-tests)

    add_executable(es-rust-ui-texts-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_texts_parity_tests.cpp
        ${ES_STRINGUTIL})
    target_include_directories(es-rust-ui-texts-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/es-core/src)
    target_link_libraries(es-rust-ui-texts-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-ui-texts-parity-tests COMMAND es-rust-ui-texts-parity-tests)

    add_executable(es-rust-ui-layout-parity-tests
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/ui_layout_parity_tests.cpp)
    target_include_directories(es-rust-ui-layout-parity-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(es-rust-ui-layout-parity-tests PRIVATE es-rust)
    add_test(NAME es-rust-ui-layout-parity-tests COMMAND es-rust-ui-layout-parity-tests)

endif()
