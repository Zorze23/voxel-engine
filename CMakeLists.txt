cmake_minimum_required(VERSION 3.16)
project(VoxelEngine LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
if(POLICY CMP0135)
  cmake_policy(SET CMP0135 NEW)
endif()

option(VOX_BUILD_GAME  "Build the windowed game (downloads GLFW)" ON)
option(VOX_BUILD_TESTS "Build unit tests (downloads GoogleTest)"  ON)

include(FetchContent)
find_package(Threads REQUIRED)

if(MSVC)
  set(VOX_WARNINGS /W4 /permissive-)
else()
  set(VOX_WARNINGS -Wall -Wextra -Wpedantic)
endif()

# ---- Core engine: no graphics dependencies, fully unit-testable -------------
add_library(voxcore STATIC
  src/core/Noise.cpp
  src/core/TerrainGenerator.cpp
  src/core/Mesher.cpp
  src/core/Raycast.cpp
  src/core/World.cpp
)
target_include_directories(voxcore PUBLIC src)
target_link_libraries(voxcore PUBLIC Threads::Threads)
target_compile_options(voxcore PRIVATE ${VOX_WARNINGS})

# ---- Headless benchmark ------------------------------------------------------
add_executable(voxbench bench/bench.cpp)
target_link_libraries(voxbench PRIVATE voxcore)
target_compile_options(voxbench PRIVATE ${VOX_WARNINGS})

# ---- Game --------------------------------------------------------------------
if(VOX_BUILD_GAME)
  set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_WAYLAND  OFF CACHE BOOL "" FORCE) # X11 only on Linux: fewer system deps
  FetchContent_Declare(glfw
    URL https://github.com/glfw/glfw/releases/download/3.4/glfw-3.4.zip)
  FetchContent_MakeAvailable(glfw)

  add_executable(voxel
    src/main.cpp
    src/render/gl.cpp
    src/render/Shader.cpp
    src/render/Renderer.cpp
  )
  target_link_libraries(voxel PRIVATE voxcore glfw)
  target_compile_options(voxel PRIVATE ${VOX_WARNINGS})
endif()

# ---- Tests -------------------------------------------------------------------
if(VOX_BUILD_TESTS)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip)
  FetchContent_MakeAvailable(googletest)

  enable_testing()
  add_executable(voxtests tests/test_core.cpp)
  target_link_libraries(voxtests PRIVATE voxcore GTest::gtest_main)
  include(GoogleTest)
  gtest_discover_tests(voxtests)
endif()
