cmake_minimum_required(VERSION 3.20)
project(SnowDesk LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:/utf-8> $<$<COMPILE_LANGUAGE:CXX>:/W4>)
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

file(GLOB CORE_SOURCES CONFIGURE_DEPENDS src/core/*.cpp src/core/*.h)
file(GLOB WIN_SOURCES CONFIGURE_DEPENDS src/win/*.cpp src/win/*.h)
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp tests/*.h)

add_library(core STATIC ${CORE_SOURCES})
set_target_properties(core PROPERTIES LINKER_LANGUAGE CXX)
target_include_directories(core PUBLIC src)

add_executable(SnowDesk WIN32 ${WIN_SOURCES} res/app.rc res/app.manifest)
target_link_libraries(SnowDesk PRIVATE core d3d11 d2d1 dxgi dcomp dwmapi shell32 shlwapi ole32 wtsapi32)

# Load system libraries from System32 only, never from the folder the exe was copied to.
target_link_options(SnowDesk PRIVATE /DEPENDENTLOADFLAG:0x800)

add_executable(tests ${TEST_SOURCES})
target_link_libraries(tests PRIVATE core)
