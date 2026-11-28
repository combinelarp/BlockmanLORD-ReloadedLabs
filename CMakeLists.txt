##############################################################
# BlockmanLORD - Engine-10096 integration build
#
# Targets:
#   Core            shared Lord Engine-10096 core (engine/)
#   LordLogic       preserved 2020 game logic (logic/)
#   BlordCompat     compatibility/translation layer
#   BlordCompatTests compatibility verification
#   GameServer      2020-style server bootstrap on Engine-10096
#
# The 2023 client sources in the reference package are decompiler
# output (IDA pseudocode with unresolved func_* symbols) and are not
# compiled here; see UPGRADE_PROGRESS.md.
##############################################################
cmake_minimum_required(VERSION 3.20)

# The Engine-10096 Win32 dependencies (FreeImage, FreeType, zlib, g3log,
# RakNet) ship only as release-runtime import libraries. Use the dynamic
# release CRT in every configuration so Debug and Release both link them.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL" CACHE STRING "" FORCE)
endif()

project(blord VERSION 10096 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(BLORD_BUILD_SERVER "Build the BlockmanLORD game server" ON)
option(BLORD_BUILD_TESTS "Build compatibility verification" ON)
option(BLORD_BUILD_CLIENT "Build the 2023 client (requires recovered client sources)" OFF)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

# ---------------------------------------------------------------------------
# Shared engine. Engine-10096's CMake expects these variables.
# ---------------------------------------------------------------------------
set(LORD_ROOT_PATH "${CMAKE_SOURCE_DIR}/engine")
set(LORD_SRC_PATH "${LORD_ROOT_PATH}/Src")
set(LORD_DEP_PATH "${LORD_ROOT_PATH}/Dependencies")
set(LORD_LIB_PATH "${CMAKE_BINARY_DIR}/lib")
set(LORD_STATIC TRUE CACHE BOOL "Static engine build" FORCE)
set(LORD_INCLUDE_GUI ON CACHE BOOL "Engine GUI subsystem" FORCE)

if(WIN32)
    set(LORD_PLATFORM_WIN32 TRUE)
elseif(ANDROID)
    set(LORD_PLATFORM_ANDROID TRUE)
else()
    set(LORD_PLATFORM_LINUX TRUE)
endif()

add_subdirectory("${LORD_SRC_PATH}/Core" "${CMAKE_BINARY_DIR}/engine_core")
if(MSVC)
    set_target_properties(Core PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
endif()
set_target_properties(Core PROPERTIES OUTPUT_NAME LordCore FOLDER "Engine")
add_library(LordCore ALIAS Core)

# ---------------------------------------------------------------------------
# Preserved 2020 game logic.
# ---------------------------------------------------------------------------
add_subdirectory("${CMAKE_SOURCE_DIR}/logic" "${CMAKE_BINARY_DIR}/logic")

# ---------------------------------------------------------------------------
# Compatibility / translation layer.
# ---------------------------------------------------------------------------
add_subdirectory("${CMAKE_SOURCE_DIR}/compatibility" "${CMAKE_BINARY_DIR}/compatibility")

# ---------------------------------------------------------------------------
# Server.
# ---------------------------------------------------------------------------
if(BLORD_BUILD_SERVER)
    add_subdirectory("${CMAKE_SOURCE_DIR}/source/server" "${CMAKE_BINARY_DIR}/server")
endif()

# ---------------------------------------------------------------------------
# Client. The 2023 decompiled client is not buildable source; keep the
# target opt-in and fail with a clear message instead of shipping a stub.
# ---------------------------------------------------------------------------
if(BLORD_BUILD_CLIENT)
    if(EXISTS "${CMAKE_SOURCE_DIR}/source/client/main.cpp")
        add_subdirectory("${CMAKE_SOURCE_DIR}/source/client" "${CMAKE_BINARY_DIR}/client")
    else()
        message(FATAL_ERROR
            "BLORD_BUILD_CLIENT=ON but source/client/main.cpp does not exist. "
            "The decompiled 2023 client (decompilednewclient) is IDA pseudocode, "
            "not compilable C++; see UPGRADE_PROGRESS.md for the client status.")
    endif()
endif()

# ---------------------------------------------------------------------------
# Tests.
# ---------------------------------------------------------------------------
if(BLORD_BUILD_TESTS)
    enable_testing()
endif()
