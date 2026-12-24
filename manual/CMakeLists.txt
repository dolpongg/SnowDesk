cmake_minimum_required(VERSION 3.20)
project(Studio CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
add_compile_options(/utf-8 /W4)
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
file(GLOB CORE_SOURCES CONFIGURE_DEPENDS ${ROOT}/src/core/*.cpp)
add_executable(studio studio.cpp ${ROOT}/src/win/renderer.cpp ${ROOT}/src/win/festive.cpp ${CORE_SOURCES})
target_include_directories(studio PRIVATE ${ROOT}/src)
target_link_libraries(studio PRIVATE d3d11 d2d1 dxgi dcomp)
