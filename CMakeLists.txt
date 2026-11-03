cmake_minimum_required(VERSION 3.16)
project(recludium LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# We set optimisation flags ourselves (size first), so clear the defaults.
if(MSVC)
  set(CMAKE_CXX_FLAGS_RELEASE "/DNDEBUG")
else()
  set(CMAKE_CXX_FLAGS_RELEASE "-DNDEBUG")
endif()

set(SRC src/main.cpp src/buffer.cpp)
if(WIN32)
  list(APPEND SRC src/platform_win.cpp)
else()
  list(APPEND SRC src/platform_posix.cpp)   # Linux (and macOS later)
endif()

add_executable(recludium ${SRC})

if(MSVC)
  target_compile_options(recludium PRIVATE /W4 /GR- $<$<CONFIG:Release>:/O1 /GL>)
  target_compile_definitions(recludium PRIVATE _CRT_SECURE_NO_WARNINGS)
  target_link_options(recludium PRIVATE $<$<CONFIG:Release>:/LTCG /OPT:REF /OPT:ICF>)
else()
  target_compile_options(recludium PRIVATE
    -Wall -Wextra -fno-exceptions -fno-rtti
    -ffunction-sections -fdata-sections
    $<$<CONFIG:Release>:-Os>)
  if(APPLE)
    target_link_options(recludium PRIVATE -Wl,-dead_strip)
  else()
    target_link_options(recludium PRIVATE -Wl,--gc-sections $<$<CONFIG:Release>:-s>)
  endif()
  if(MINGW)
    target_link_options(recludium PRIVATE -static)   # no DLL dependencies
  endif()
endif()
