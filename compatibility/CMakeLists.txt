##############################################################
# Compatibility + translation layer between the 2020 Logic/Server
# and the shared Engine-10096 core.
##############################################################
cmake_minimum_required(VERSION 3.20)

project(BlordCompatibility LANGUAGES CXX)

set(COMPAT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}")
set(BLORD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")

add_library(BlordCompat STATIC
    "${COMPAT_ROOT}/filesystem/MediaPath.cpp"
    "${COMPAT_ROOT}/api/EngineRuntime.cpp"
    "${COMPAT_ROOT}/networking/PacketCodec.cpp"
    "${COMPAT_ROOT}/networking/GameNetwork.cpp"
    "${COMPAT_ROOT}/networking/GameCmdMgr.cpp"
    "${COMPAT_ROOT}/legacy/EntityRtti.cpp"
)

target_include_directories(BlordCompat PUBLIC
    "${COMPAT_ROOT}"
    "${BLORD_ROOT}/engine/Src/Core"
    "${BLORD_ROOT}/logic/Src"
    "${BLORD_ROOT}/logic/dependencies/win32"
)

target_compile_features(BlordCompat PUBLIC cxx_std_17)
target_compile_definitions(BlordCompat PUBLIC LORD_STATIC _CRT_SECURE_NO_WARNINGS)

if(MSVC)
    target_compile_options(BlordCompat PRIVATE /bigobj)
endif()

if(TARGET Core)
    target_link_libraries(BlordCompat PUBLIC Core)
endif()

if(TARGET LordLogic)
    target_link_libraries(BlordCompat PUBLIC LordLogic)
endif()

if(WIN32)
    # Engine-10096 Core has static dependencies on the Win32 SDK libs that
    # ship under engine/Dependencies. A static "Core" target does not carry
    # those through, so consumers link them explicitly here.
    target_link_directories(BlordCompat PUBLIC
        "${BLORD_ROOT}/engine/Dependencies/FreeImage/Win32/Lib"
        "${BLORD_ROOT}/engine/Dependencies/FreeType/Win32/Lib"
        "${BLORD_ROOT}/engine/Dependencies/Zlib/Win32/Lib"
        "${BLORD_ROOT}/engine/Dependencies/g3log/win32/lib"
        "${BLORD_ROOT}/engine/Dependencies/Lua/Win32/Lib"
    )
    target_link_libraries(BlordCompat PUBLIC
        FreeImage FreeType zlib g3logger lua
        ws2_32 winmm
    )
endif()

option(BLORD_BUILD_TESTS "Build compatibility verification executables" ON)

if(BLORD_BUILD_TESTS)
    add_executable(BlordCompatTests "${COMPAT_ROOT}/tests/CompatibilityTests.cpp")
    target_link_libraries(BlordCompatTests PRIVATE BlordCompat)
    set_target_properties(BlordCompatTests PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    # Run from the repository root so that ./Media is discoverable through the
    # same convention used by the 2020 server.
    add_test(NAME compat_checks
        COMMAND BlordCompatTests "${BLORD_ROOT}")
    set_tests_properties(compat_checks PROPERTIES WORKING_DIRECTORY "${BLORD_ROOT}")
endif()
