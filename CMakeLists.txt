cmake_minimum_required(VERSION 3.20)
project(GarryCatEngine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS OFF)

option(GARRYCAT_STATIC_ENGINE "Link engine statically into executables instead of building engine.dll" ON)

if(NOT WIN32)
    message(FATAL_ERROR "GarryCatEngine requires Windows and DirectX 11.")
endif()

enable_language(RC)

# Engine library (STATIC by default for self-contained EXEs, or SHARED for engine.dll)
if(GARRYCAT_STATIC_ENGINE)
    add_library(engine STATIC
        engine/src/Assets.cpp
        engine/src/Audio.cpp
        engine/src/Weapon.cpp
        engine/src/World.cpp
        engine/src/Engine.cpp
    )
    target_compile_definitions(engine
        PUBLIC
            GARRYCAT_STATIC_LIB
            UNICODE
            _UNICODE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
    )
else()
    add_library(engine SHARED
        engine/src/Assets.cpp
        engine/src/Audio.cpp
        engine/src/Weapon.cpp
        engine/src/World.cpp
        engine/src/Engine.cpp
    )
    target_compile_definitions(engine
        PRIVATE
            GARRYCAT_BUILD_DLL
            UNICODE
            _UNICODE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
        PUBLIC
            UNICODE
            _UNICODE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
    )
endif()

target_include_directories(engine
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/engine/src
)

target_link_libraries(engine
    PRIVATE
        d3d11
        dxgi
        d3dcompiler
        user32
        gdi32
        winmm
)

function(garrycat_configure_static_exe target_name)
    target_compile_definitions(${target_name}
        PRIVATE
            UNICODE
            _UNICODE
            NOMINMAX
            WIN32_LEAN_AND_MEAN
    )

    if(MINGW)
        target_link_options(${target_name}
            PRIVATE
                -municode
                -static
                -static-libgcc
                -static-libstdc++
        )
    elseif(MSVC)
        set_property(TARGET ${target_name} PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
        )
    endif()

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets")
        add_custom_command(TARGET ${target_name} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${target_name}>/assets"
            COMMAND ${CMAKE_COMMAND} -E copy_directory
                "${CMAKE_CURRENT_SOURCE_DIR}/assets"
                "$<TARGET_FILE_DIR:${target_name}>/assets"
        )
    endif()
endfunction()

# Doom-Style Game Executable
configure_file(
    game/src/resources.rc.in
    "${CMAKE_CURRENT_BINARY_DIR}/thebackendgatedemo.rc"
    @ONLY
)
add_executable(idk WIN32
    "${CMAKE_CURRENT_BINARY_DIR}/thebackendgatedemo.rc"
    game/src/main.cpp
    game/src/mainmenu.cpp
    game/src/autosave.cpp
    game/src/background.cpp
    game/src/item_health.cpp
    game/src/MapGenerator.cpp
    game/src/GameRenderer.cpp
    game/src/npc/evil_ghost.cpp
    game/src/render/AllTextures.cpp
    game/src/render/Shader.cpp
)
target_link_libraries(idk
    PRIVATE
        engine
        winmm
        d3d11
        d3dcompiler
        windowscodecs
        ole32
        user32
        gdi32
        shell32
)
set_target_properties(idk PROPERTIES OUTPUT_NAME thebackendgatedemo)
garrycat_configure_static_exe(idk)

# Map Editor Executable (bin/mapeditor.exe)
add_executable(mapeditor WIN32
    mapeditor/src/main.cpp
)
target_link_libraries(mapeditor
    PRIVATE
        engine
        d3d11
        d3dcompiler
        comdlg32
        user32
        gdi32
)
set_target_properties(mapeditor PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_DEBUG "${CMAKE_BINARY_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_BINARY_DIR}/bin"
)
garrycat_configure_static_exe(mapeditor)