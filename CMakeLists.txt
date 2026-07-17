cmake_minimum_required(VERSION 3.20)
project(WindowPlacement VERSION 1.0.0 LANGUAGES CXX)

add_executable(WindowPlacement WIN32
    src/main.cpp
    src/Config.cpp
    src/State.cpp
    src/Logger.cpp
    src/WinEventHook.cpp
    src/WindowManager.cpp
    resources/WindowPlacement.rc
)

target_include_directories(WindowPlacement PRIVATE src)
target_compile_features(WindowPlacement PRIVATE cxx_std_17)
target_compile_definitions(WindowPlacement PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX
    WINVER=0x0A00 _WIN32_WINNT=0x0A00)
if(MSVC)
    target_compile_options(WindowPlacement PRIVATE /W4 /permissive- /EHsc /utf-8)
    target_link_options(WindowPlacement PRIVATE /MANIFEST:NO)
endif()
if(MINGW)
    # Select the Unicode GUI CRT entry point, which forwards to wWinMain.
    target_link_options(WindowPlacement PRIVATE -municode)
endif()
target_link_libraries(WindowPlacement PRIVATE Shlwapi Advapi32)

install(TARGETS WindowPlacement RUNTIME DESTINATION .)
install(FILES config.ini DESTINATION .)
