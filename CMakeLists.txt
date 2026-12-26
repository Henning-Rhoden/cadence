cmake_minimum_required(VERSION 3.28)
project(Cadence VERSION 0.9.12 DESCRIPTION "Cadence - modern audio player" LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF) # no C++ modules; keeps compile_commands usable by clang-tidy

option(CADENCE_BUILD_APP         "Build the Qt/QML application" ON)
option(CADENCE_BUILD_TESTS       "Build unit tests (Catch2)"    ON)
option(CADENCE_ENABLE_MPRIS      "Linux: MPRIS/D-Bus media controls + media keys" ON)
option(CADENCE_ENABLE_SANITIZERS "ASan + UBSan (dev only)"      OFF)
option(CADENCE_ENABLE_TSAN       "ThreadSanitizer (dev only)"    OFF)
option(CADENCE_ENABLE_LTO        "Link-time optimization"        OFF)
option(CADENCE_ENABLE_HARDENING "Linux hardening flags"          ON)
option(CADENCE_BUNDLE_QT         "Copy Qt runtime + QML plugins into the install prefix" OFF)
option(CADENCE_WARNINGS_AS_ERRORS "Treat warnings as errors"    OFF)
option(CADENCE_ENABLE_TEST_HOOKS "Build test/screenshot environment hooks" OFF)

add_library(cadence_options INTERFACE)
target_compile_options(cadence_options INTERFACE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Wshadow -Wdouble-promotion -Wformat=2 -Wundef>
    $<$<AND:$<BOOL:${CADENCE_WARNINGS_AS_ERRORS}>,$<CXX_COMPILER_ID:GNU,Clang>>:-Werror>)

# __CET__ is only available on x86/x86-64 toolchains that support CET.
if(CADENCE_ENABLE_HARDENING AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang"
        AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|i.86")
    target_compile_options(cadence_options INTERFACE -fcf-protection=full)
endif()

if(CADENCE_ENABLE_HARDENING AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(cadence_options INTERFACE
        -fstack-protector-strong
        -fstack-clash-protection
        -ftrivial-auto-var-init=zero
        # Qt from the official Linux packages is built with direct external data access;
        # executables compiled with -fPIE then crash in QGuiApplication::screenAdded.
        -fPIC
        $<$<OR:$<CONFIG:Release>,$<CONFIG:RelWithDebInfo>,$<CONFIG:MinSizeRel>>:-D_FORTIFY_SOURCE=3>)
    target_link_options(cadence_options INTERFACE -pie -Wl,-z,relro,-z,now)
endif()
if(CADENCE_ENABLE_SANITIZERS)
    target_compile_options(cadence_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(cadence_options INTERFACE -fsanitize=address,undefined)
endif()
if(CADENCE_ENABLE_TSAN AND CADENCE_ENABLE_SANITIZERS)
    message(FATAL_ERROR "CADENCE_ENABLE_TSAN and CADENCE_ENABLE_SANITIZERS cannot be combined")
endif()
if(CADENCE_ENABLE_TSAN)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        message(FATAL_ERROR "CADENCE_ENABLE_TSAN requires Clang: GCC does not support "
                            "atomic_thread_fence under -fsanitize=thread")
    endif()
    target_compile_options(cadence_options INTERFACE -fsanitize=thread -fno-omit-frame-pointer)
    target_link_options(cadence_options INTERFACE -fsanitize=thread)
endif()

if(CADENCE_ENABLE_LTO AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    include(CheckIPOSupported)
    check_ipo_supported(RESULT cadence_ipo_ok OUTPUT cadence_ipo_error)
    if(cadence_ipo_ok)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
    else()
        message(WARNING "LTO requested but not supported: ${cadence_ipo_error}")
    endif()
endif()

include(cmake/Dependencies.cmake)

add_subdirectory(src/core)
if(CADENCE_BUILD_APP)
    add_subdirectory(src/app)
endif()
if(CADENCE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
