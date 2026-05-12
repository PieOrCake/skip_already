cmake_minimum_required(VERSION 3.15)

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_C_COMPILER x86_64-w64-mingw32-gcc)
set(CMAKE_CXX_COMPILER x86_64-w64-mingw32-g++)
set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)

project(SkipAlready)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_FLAGS_RELEASE "-Os -DNDEBUG")

set(CMAKE_EXE_LINKER_FLAGS "-static -static-libgcc -static-libstdc++")
set(CMAKE_SHARED_LINKER_FLAGS "-static -static-libgcc -static-libstdc++")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -static-libgcc -static-libstdc++ -DWIN32_LEAN_AND_MEAN")

include_directories(
    ${CMAKE_SOURCE_DIR}/include
    ${CMAKE_SOURCE_DIR}/lib
    ${CMAKE_SOURCE_DIR}/lib/imgui
    ${CMAKE_SOURCE_DIR}/src
)

set(IMGUI_SOURCES
    lib/imgui/imgui.cpp
    lib/imgui/imgui_draw.cpp
    lib/imgui/imgui_tables.cpp
    lib/imgui/imgui_widgets.cpp
)

set(SOURCES
    src/dllmain.cpp
    src/Config.cpp
    src/Navigator.cpp
    src/Macro.cpp
    src/Recorder.cpp
    src/ProximityMonitor.cpp
    src/MacroPlayer.cpp
    src/UI.cpp
    ${IMGUI_SOURCES}
)

add_library(SkipAlready SHARED ${SOURCES})
set_target_properties(SkipAlready PROPERTIES SUFFIX ".dll" PREFIX "")

target_link_options(SkipAlready PRIVATE
    -Wl,--kill-at
    ${CMAKE_SOURCE_DIR}/addon.def
)

target_link_libraries(SkipAlready gdi32 wininet shell32)

set_target_properties(SkipAlready PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
)
