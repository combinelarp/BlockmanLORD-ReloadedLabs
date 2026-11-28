##############################################################
# BlockmanLORD GameServer (Engine-10096 + 2020 logic)
##############################################################
cmake_minimum_required(VERSION 3.20)

project(GameServer LANGUAGES CXX)

get_filename_component(BLORD_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(GameServer
    "${CMAKE_CURRENT_SOURCE_DIR}/main.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/blord_server.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/ServerScriptHost.cpp"
)

target_include_directories(GameServer PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${BLORD_ROOT}/compatibility"
    "${BLORD_ROOT}/logic/Src"
    "${BLORD_ROOT}/engine/Src/Core"
    "${BLORD_ROOT}/logic/dependencies/curl/win32/include"
    "${BLORD_ROOT}/engine/Dependencies/rapidjson/Include"
)

target_compile_definitions(GameServer PRIVATE LORD_STATIC _CRT_SECURE_NO_WARNINGS)
target_link_libraries(GameServer PRIVATE BlordCompat)

# ServerScriptHost.cpp pulls in the logic Lua class registration units, which
# is far more than 65535 sections without /bigobj.
if(MSVC)
    target_compile_options(GameServer PRIVATE /bigobj)
endif()

if(WIN32)
    # Original server used libcurl (through cpr) for ManorRequest/HttpRequest.
    target_link_directories(GameServer PRIVATE
        "${BLORD_ROOT}/logic/dependencies/curl/win32/lib")
    target_link_libraries(GameServer PRIVATE
        libcurl_imp crypt32 wldap32 normaliz)

    # Runtime DLLs required by libcurl and the engine resource stack.
    add_custom_command(TARGET GameServer POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${BLORD_ROOT}/logic/dependencies/curl/win32/lib/libcurl.dll"
            "$<TARGET_FILE_DIR:GameServer>"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${BLORD_ROOT}/engine/Dependencies/FreeImage/Win32/Bin/FreeImage.dll"
            "$<TARGET_FILE_DIR:GameServer>"
        COMMENT "Copying GameServer runtime DLLs")
endif()

set_target_properties(GameServer PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
