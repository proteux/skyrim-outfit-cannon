cmake_minimum_required(VERSION 3.21)

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" OUTFITCANNON_VERSION)
string(STRIP "${OUTFITCANNON_VERSION}" OUTFITCANNON_VERSION)

project(OutfitCannon VERSION ${OUTFITCANNON_VERSION} DESCRIPTION "Outfit Composer for Skyrim SE" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(CTest)

find_package(nlohmann_json CONFIG REQUIRED)
find_package(CommonLibSSE CONFIG REQUIRED)

option(OUTFITCANNON_DEBUG "Verbose Outfit Cannon debug logging (OutfitCannon.log)" OFF)

configure_file(src/Version.h.in "${CMAKE_CURRENT_BINARY_DIR}/generated/Version.h" @ONLY)

add_library(outfitcannon_core STATIC
    src/model/Slots.cpp
    src/model/FormRef.cpp
    src/model/Preset.cpp
    src/model/Assignment.cpp
    src/model/CopyLedger.cpp
)
target_include_directories(outfitcannon_core PUBLIC src "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(outfitcannon_core PUBLIC nlohmann_json::nlohmann_json)

add_commonlibsse_plugin(${PROJECT_NAME}
    NAME "OutfitCannon"
    AUTHOR "proteux"
    USE_ADDRESS_LIBRARY
    SOURCES
        src/main.cpp
        src/game/Papyrus.cpp
        src/game/PapyrusNatives.cpp
        src/game/Targets.cpp
        src/game/Catalog.cpp
        src/game/Camera.cpp
        src/game/PreviewStage.cpp
        src/game/Session.cpp
        src/game/Clipboard.cpp
        src/game/ApplyOutfit.cpp
        src/game/Assignments.cpp
        src/game/BodySync.cpp
        src/game/Nff.cpp
        src/game/PlayerItems.cpp
        src/game/Task.cpp
        src/ui/App.cpp
)
target_include_directories(${PROJECT_NAME} PRIVATE src include "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(${PROJECT_NAME} PRIVATE outfitcannon_core)
target_precompile_headers(${PROJECT_NAME} PRIVATE src/pch.h)
if(MSVC)
    # Keep this machine's folder names out of the DLL (__FILE__ and the PDB path).
    cmake_path(NATIVE_PATH CMAKE_CURRENT_SOURCE_DIR OUTFITCANNON_NATIVE_DIR)
    foreach(target outfitcannon_core ${PROJECT_NAME})
        target_compile_options(${target} PRIVATE "/d1trimfile:${OUTFITCANNON_NATIVE_DIR}")
    endforeach()
    target_link_options(${PROJECT_NAME} PRIVATE "/PDBALTPATH:%_PDB%")
endif()
if(OUTFITCANNON_DEBUG)
    target_compile_definitions(${PROJECT_NAME} PRIVATE OUTFITCANNON_DEBUG=1)
    message(STATUS "OutfitCannon debug logging ON")
endif()

if(BUILD_TESTING)
    add_executable(outfitcannon_tests tests/main.cpp)
    target_link_libraries(outfitcannon_tests PRIVATE outfitcannon_core)
    add_test(NAME outfitcannon_tests COMMAND outfitcannon_tests)
endif()
