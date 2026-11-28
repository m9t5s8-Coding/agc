cmake_minimum_required(VERSION 3.20)

project(agc VERSION 1.0.0 LANGUAGES CXX)

include(GNUInstallDirs)

# Single-config generators (Ninja, Makefiles) need an explicit default.
# Multi-config generators (Visual Studio, Ninja Multi-Config) pick the
# configuration at build time, so CMAKE_BUILD_TYPE is left alone there.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()
set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS
  Debug Release RelWithDebInfo MinSizeRel)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# nlohmann/json is consumed as a real CMake package.  Configure with e.g.
# -DCMAKE_PREFIX_PATH=<prefix> if it is installed outside the default paths.
find_package(nlohmann_json REQUIRED)

file(GLOB_RECURSE  APP_SRC "${CMAKE_SOURCE_DIR}/src/*cpp")
add_executable(agc ${APP_SRC})

target_link_libraries(agc PRIVATE nlohmann_json::nlohmann_json)

# Platform macro used by the LLVM backend to pick the target triple and the
# runtime I/O helpers.  WIN32 covers both MinGW and MSVC toolchains.
if(WIN32)
  target_compile_definitions(agc PRIVATE
    AGC_PLATFORM_WINDOWS=1
    NOMINMAX
    WIN32_LEAN_AND_MEAN
  )
  if(MSVC)
    target_compile_options(agc PRIVATE /utf-8 /permissive-)
    target_compile_options(agc PRIVATE $<$<CONFIG:Release>:/O2>)
  endif()
else()
  target_compile_definitions(agc PRIVATE AGC_PLATFORM_LINUX=1)
  target_compile_options(agc PRIVATE $<$<CONFIG:Release>:-O2>)
endif()

# Compiled-in library roots.  `${PREFIX}` in installed agc.mod files expands to
# AGC_INSTALL_PREFIX; AGC_SYSTEM_MODULE_ROOT is the default source-library root.
target_compile_definitions(agc PRIVATE
  AGC_INSTALL_PREFIX="${CMAKE_INSTALL_PREFIX}"
  AGC_SYSTEM_MODULE_ROOT="${CMAKE_INSTALL_FULL_DATADIR}/agc/modules"
)

target_include_directories(
  agc PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

set(AGC_MODULE_INSTALL_DIR "${CMAKE_INSTALL_DATADIR}/agc/modules")

install(TARGETS agc RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# Installed `ag` package: the manifest sits beside its module files.
install(DIRECTORY "${CMAKE_SOURCE_DIR}/lib/ag/"
        DESTINATION "${AGC_MODULE_INSTALL_DIR}/ag"
        FILES_MATCHING PATTERN "*.ag" PATTERN "agc.mod"
)
