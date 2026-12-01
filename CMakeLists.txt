cmake_minimum_required(VERSION 3.20)
project(FrutiAeroWorldHD
        VERSION 1.0.0
        DESCRIPTION "A procedural Frutiger Aero (2004-2010) world: C++17 engine, C core, Lua scripting, GLSL/HLSL shaders"
        LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(FRUTI_BUILD_GAME  "Build the game executable (downloads GLFW, Lua and miniaudio)" ON)
option(FRUTI_BUILD_TESTS "Build the headless test-suite (no GPU, audio device or Lua needed)" ON)
set(FRUTI_RENDERER "GL" CACHE STRING "Rendering backend: GL (OpenGL 3.3 + GLSL) or D3D11 (Windows, HLSL)")
set_property(CACHE FRUTI_RENDERER PROPERTY STRINGS GL D3D11)

function(fruti_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /utf-8)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra)
  endif()
endfunction()

# ---------------------------------------------------------------------------------------------
# fruti_core: everything that needs no GPU, audio device or scripting runtime (C + C++17).
# ---------------------------------------------------------------------------------------------
add_library(fruti_core STATIC
  src/core/noise.c
  src/core/geometry.cpp
  src/core/terrain.cpp
  src/core/world.cpp
  src/core/player.cpp
  src/core/synth.cpp
  src/core/hud.cpp
  src/core/game.cpp
  src/core/settings.cpp)
target_include_directories(fruti_core PUBLIC src)
if(UNIX)
  target_link_libraries(fruti_core PUBLIC m)
endif()
fruti_warnings(fruti_core)

if(FRUTI_BUILD_TESTS)
  enable_testing()
  add_executable(fruti_tests tests/test_core.cpp)
  target_link_libraries(fruti_tests PRIVATE fruti_core)
  fruti_warnings(fruti_tests)
  add_test(NAME core COMMAND fruti_tests)
endif()

# ---------------------------------------------------------------------------------------------
# Game executable
# ---------------------------------------------------------------------------------------------
if(FRUTI_BUILD_GAME)
  include(FetchContent)
  set(FETCHCONTENT_QUIET OFF)

  # GLFW (window, input, GL context)
  set(GLFW_BUILD_DOCS     OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_TESTS    OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(GLFW_INSTALL        OFF CACHE BOOL "" FORCE)
  set(GLFW_BUILD_WAYLAND  OFF CACHE BOOL "" FORCE)   # X11 only on Linux: fewer system dependencies
  FetchContent_Declare(glfw GIT_REPOSITORY https://github.com/glfw/glfw.git GIT_TAG 3.4 GIT_SHALLOW TRUE)

  # Lua 5.4 (plain C sources; we build the library ourselves, the tarball has no CMakeLists.txt)
  FetchContent_Declare(lua URL https://www.lua.org/ftp/lua-5.4.7.tar.gz DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

  # miniaudio (single header). Its own CMakeLists is skipped on purpose: we only need miniaudio.h.
  FetchContent_Declare(miniaudio GIT_REPOSITORY https://github.com/mackron/miniaudio.git GIT_TAG 0.11.21
                       GIT_SHALLOW TRUE SOURCE_SUBDIR fruti_skip_cmake)

  FetchContent_MakeAvailable(glfw lua miniaudio)

  file(GLOB LUA_SOURCES "${lua_SOURCE_DIR}/src/*.c")
  list(FILTER LUA_SOURCES EXCLUDE REGEX "/(lua|luac)\\.c$")   # interpreter / compiler front-ends
  add_library(lua_lib STATIC ${LUA_SOURCES})
  target_include_directories(lua_lib PUBLIC "${lua_SOURCE_DIR}/src")
  if(UNIX)
    target_link_libraries(lua_lib PUBLIC m)
  endif()

  set(GAME_SOURCES
    src/main.cpp
    src/platform/audio_device.cpp
    src/platform/lua_script.cpp)

  if(FRUTI_RENDERER STREQUAL "D3D11")
    if(NOT WIN32)
      message(FATAL_ERROR "FRUTI_RENDERER=D3D11 requires Windows. Use -DFRUTI_RENDERER=GL.")
    endif()
    list(APPEND GAME_SOURCES src/render/renderer_d3d11.cpp)
  elseif(FRUTI_RENDERER STREQUAL "GL")
    list(APPEND GAME_SOURCES src/render/renderer_gl.cpp src/platform/gl_loader.c)
  else()
    message(FATAL_ERROR "FRUTI_RENDERER must be GL or D3D11 (got '${FRUTI_RENDERER}').")
  endif()

  add_executable(frutiaero ${GAME_SOURCES})
  target_link_libraries(frutiaero PRIVATE fruti_core glfw lua_lib)
  target_include_directories(frutiaero PRIVATE "${miniaudio_SOURCE_DIR}")
  fruti_warnings(frutiaero)

  if(FRUTI_RENDERER STREQUAL "D3D11")
    target_compile_definitions(frutiaero PRIVATE FRUTI_USE_D3D11)
    target_link_libraries(frutiaero PRIVATE d3d11 d3dcompiler dxgi)
  endif()
  if(UNIX AND NOT APPLE)
    target_link_libraries(frutiaero PRIVATE pthread dl m)
  endif()

  # Data lives next to the executable (the game also finds it when started from the repository root).
  add_custom_command(TARGET frutiaero POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/scripts" "$<TARGET_FILE_DIR:frutiaero>/scripts"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/shaders" "$<TARGET_FILE_DIR:frutiaero>/shaders"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CMAKE_SOURCE_DIR}/settings.json" "$<TARGET_FILE_DIR:frutiaero>/settings.json"
    COMMENT "Copying scripts, shaders and settings next to the executable")

  install(TARGETS frutiaero RUNTIME DESTINATION .)
  install(DIRECTORY scripts shaders DESTINATION .)
  install(FILES settings.json README.md LICENSE DESTINATION .)
endif()
