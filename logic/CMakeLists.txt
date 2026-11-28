##############################################################
# GameLogic (2020) - built against the shared Engine-10096 core
##############################################################
cmake_minimum_required(VERSION 3.20)

# Match the release-runtime Win32 dependencies imported with the legacy
# logic (RakNet is provided as a /MD release library).
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL" CACHE STRING "" FORCE)
endif()

project(LordLogic LANGUAGES CXX)

set(LOGIC_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(BLORD_ENGINE_ROOT "${LOGIC_ROOT}/../engine")
set(BLORD_ENGINE_DEPS "${BLORD_ENGINE_ROOT}/Dependencies")
set(BLORD_LOGIC_DEPS "${LOGIC_ROOT}/dependencies")

file(GLOB_RECURSE LOGIC_SOURCES
    "${LOGIC_ROOT}/Src/*.cpp"
    "${LOGIC_ROOT}/Src/*.c"
)
file(GLOB_RECURSE LOGIC_HEADERS
    "${LOGIC_ROOT}/Src/*.h"
    "${LOGIC_ROOT}/Src/*.inl"
)

add_library(LordLogic STATIC ${LOGIC_SOURCES} ${LOGIC_HEADERS})
if(MSVC)
    set_target_properties(LordLogic PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")
endif()

target_include_directories(LordLogic PUBLIC
    "${LOGIC_ROOT}/Src"
    "${BLORD_ENGINE_ROOT}/Src/Core"
    "${BLORD_LOGIC_DEPS}/win32"
    "${BLORD_LOGIC_DEPS}/sparsehash/win32/include"
    "${BLORD_LOGIC_DEPS}/cpr/win32/include"
    "${BLORD_LOGIC_DEPS}/curl/win32/include"
    "${BLORD_LOGIC_DEPS}/libzippp/win32/include"
    "${BLORD_LOGIC_DEPS}/zip"
    "${BLORD_ENGINE_DEPS}/Zlib/Win32/Include"
    "${BLORD_ENGINE_DEPS}/rapidjson/Include"
    "${BLORD_ENGINE_DEPS}/RapidXml/Include"
    "${BLORD_ENGINE_DEPS}/g3log/win32/include"
    "${BLORD_ENGINE_DEPS}/Lua/Win32/Include"
)

target_compile_definitions(LordLogic PRIVATE
    LORD_STATIC
    LORD_LOGIC_EXPORTS
    _CRT_SECURE_NO_WARNINGS
    TOLUA_STATIC
)

# The legacy logic is C++11-era code. Keep it building with a modern MSVC
# without tripping over conformance-only diagnostics in third-party headers.
if(MSVC)
    target_compile_options(LordLogic PRIVATE /permissive- /Zc:__cplusplus /bigobj)
    target_compile_options(LordLogic PRIVATE /wd4996 /wd4244 /wd4267 /wd4305)
endif()

# Engine core is provided by engine/Src/Core (target "Core").
if(TARGET Core)
    target_link_libraries(LordLogic PUBLIC Core)
endif()

# RakNet: the 2020 networking layer talks RakNet's BitStream.
if(WIN32)
    target_link_directories(LordLogic PUBLIC "${BLORD_LOGIC_DEPS}/win32/raknet/lib/release")
    target_link_libraries(LordLogic PUBLIC raknet)
endif()

set_target_properties(LordLogic PROPERTIES OUTPUT_NAME LordLogic)
