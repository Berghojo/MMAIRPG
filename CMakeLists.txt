cmake_minimum_required(VERSION 3.20)
project(MMAIRPG VERSION 0.4.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

option(MM_BUILD_CLIENT "Build the graphical client (needs GLFW + OpenGL 4.5)" ON)
option(MM_BUILD_TESTS "Build unit tests" ON)
option(MM_NATIVE "Optimise for the build machine's CPU (-march=native)" OFF)

if(MSVC)
  set(MM_WARNINGS /W4 /permissive-)
else()
  set(MM_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Wno-missing-field-initializers)
  if(MM_NATIVE)
    add_compile_options(-march=native)
  endif()
endif()
find_package(Threads REQUIRED)

# ---------------------------------------------------------------------------
# Engine core: no GPU (servers, tools, tests)
add_library(mm_core STATIC
  engine/core/noise.cpp
  engine/core/jobs.cpp
  engine/gfx/image.cpp
  engine/terrain/heightfield.cpp
  engine/render/texgen.cpp
  engine/render/mesh.cpp
  engine/anim/skeleton.cpp
  engine/net/interpolation.cpp
)
target_include_directories(mm_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(mm_core PUBLIC Threads::Threads)
target_compile_options(mm_core PRIVATE ${MM_WARNINGS})

# Game content + simulation (no GPU)
add_library(mm_game_logic STATIC
  game/content/materials.cpp
  game/content/meshes.cpp
  game/content/world_rules.cpp
  game/sim/character.cpp
  game/sim/world_sim.cpp
)
target_link_libraries(mm_game_logic PUBLIC mm_core)
target_compile_options(mm_game_logic PRIVATE ${MM_WARNINGS})

# ---------------------------------------------------------------------------
if(MM_BUILD_CLIENT)
  find_package(OpenGL QUIET)
  find_package(glfw3 3.3 QUIET)
  if(NOT glfw3_FOUND)
    message(STATUS "GLFW nicht gefunden - wird via FetchContent geladen")
    include(FetchContent)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(glfw)
  endif()

  add_library(mm_gfx STATIC
    engine/gfx/gl.cpp
    engine/gfx/gpu.cpp
    engine/gfx/shader.cpp
    engine/gfx/texture.cpp
    engine/gfx/camera.cpp
    engine/gfx/sprite_batch.cpp
    engine/gfx/font.cpp
    engine/render/mesh_pool.cpp
    engine/render/atmosphere.cpp
    engine/render/vegetation.cpp
    engine/render/grass.cpp
    engine/render/renderer.cpp
    engine/terrain/terrain_renderer.cpp
    engine/platform/window.cpp
  )
  target_link_libraries(mm_gfx PUBLIC mm_core glfw)
  if(TARGET OpenGL::GL)
    target_link_libraries(mm_gfx PUBLIC OpenGL::GL)
  endif()
  target_compile_options(mm_gfx PRIVATE ${MM_WARNINGS})

  add_executable(mmairpg game/main.cpp game/game.cpp)
  target_link_libraries(mmairpg PRIVATE mm_gfx mm_game_logic)
  target_compile_options(mmairpg PRIVATE ${MM_WARNINGS})
endif()

# ---------------------------------------------------------------------------
if(MM_BUILD_TESTS)
  enable_testing()
  add_executable(mm_tests tests/test_main.cpp tests/test_core.cpp tests/test_engine.cpp tests/test_game.cpp)
  target_link_libraries(mm_tests PRIVATE mm_game_logic)
  target_compile_options(mm_tests PRIVATE ${MM_WARNINGS})
  add_test(NAME mm_tests COMMAND mm_tests)
endif()
