cmake_minimum_required(VERSION 3.28)
project(FrontiersGhost VERSION 0.2.2
                       DESCRIPTION "Frontiers Ghost Co-op"
                       LANGUAGES CXX)

set(PROJECT_AUTHOR "iTerrorBilly")
set(PROJECT_LONG_DESCRIPTION "See your friends running around the same island as ghost Sonics, live over the internet.")
string(TIMESTAMP PROJECT_BUILD_DATE "%Y-%m-%d")

set(GAME_FOLDER "D:\\Program Files\\Steam\\steamapps\\common\\SonicFrontiers" CACHE STRING "The location of your Sonic Frontiers folder.")
option(INSTALL_TO_GAME_FOLDER "Also install the mod into <game>/Mods when running the install step" ON)
cmake_path(SET GAME_FOLDER_NORMALIZED NORMALIZE ${GAME_FOLDER})

# universal-cslib asks for simple-reflection v1.0.4, a tag that no longer exists upstream.
# FetchContent keeps the first declaration, so pin the next release here before the SDK is added.
include(FetchContent)
FetchContent_Declare(simple-reflection GIT_REPOSITORY https://github.com/angryzor/simple-reflection.git GIT_TAG v1.0.5 EXCLUDE_FROM_ALL)

add_subdirectory(vendor EXCLUDE_FROM_ALL)
add_subdirectory(rangers-sdk EXCLUDE_FROM_ALL)

add_library(mod SHARED)
target_compile_features(mod PRIVATE cxx_std_20)
target_compile_options(mod PRIVATE /permissive- /utf-8)
target_compile_definitions(mod
    PRIVATE
        PROJECT_NAME="${PROJECT_NAME}"
        PROJECT_VERSION_STRING="${PROJECT_VERSION}"
)
set_target_properties(mod PROPERTIES OUTPUT_NAME ${PROJECT_NAME})
target_link_libraries(mod PRIVATE rangers-sdk detours ws2_32)
target_include_directories(mod PRIVATE src)
target_precompile_headers(mod PRIVATE src/Pch.h)
target_sources(mod
    PRIVATE
        src/DllMain.cpp
        src/Config.cpp
        src/Log.cpp
        src/Net.cpp
        src/SteamNet.cpp
        src/GhostObject.cpp
        src/Session.cpp
)

configure_file(package/mod.ini.in mod.ini)

set(STAGE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dist/${PROJECT_NAME}")
install(TARGETS mod RUNTIME DESTINATION "${STAGE_DIR}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/mod.ini" package/config_schema.json package/README.txt DESTINATION "${STAGE_DIR}")
install(CODE "
    execute_process(
        COMMAND \${CMAKE_COMMAND} -E tar cf \"${CMAKE_CURRENT_SOURCE_DIR}/dist/${PROJECT_NAME}-v${PROJECT_VERSION}.zip\" --format=zip \"${PROJECT_NAME}\"
        WORKING_DIRECTORY \"${CMAKE_CURRENT_SOURCE_DIR}/dist\"
    )
")
if(INSTALL_TO_GAME_FOLDER)
    install(TARGETS mod RUNTIME DESTINATION "${GAME_FOLDER_NORMALIZED}/Mods/${PROJECT_NAME}")
    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/mod.ini" package/config_schema.json package/README.txt DESTINATION "${GAME_FOLDER_NORMALIZED}/Mods/${PROJECT_NAME}")
endif()
