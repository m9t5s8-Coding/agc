cmake_minimum_required(VERSION 3.20)

project(agc)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

file(GLOB_RECURSE  APP_SRC "${CMAKE_SOURCE_DIR}/src/*cpp")
add_executable(agc ${APP_SRC})

# Platform macro used by the LLVM backend to pick the target triple and the
# runtime I/O helpers.  WIN32 covers both MinGW and MSVC toolchains.
if(WIN32)
  target_compile_definitions(agc PRIVATE AGC_PLATFORM_WINDOWS=1)
else()
  target_compile_definitions(agc PRIVATE AGC_PLATFORM_LINUX=1)
endif()

target_include_directories(
agc PRIVATE
${CMAKE_CURRENT_SOURCE_DIR}/include
${CMAKE_CURRENT_SOURCE_DIR}/external
)

install(TARGETS agc DESTINATION /usr/local/bin)
