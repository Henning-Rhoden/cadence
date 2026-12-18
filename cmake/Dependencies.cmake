include(FetchContent)
find_package(PkgConfig REQUIRED)

# --- System / vcpkg libraries ------------------------------------------------
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libswresample libavutil)
pkg_check_modules(TAGLIB REQUIRED IMPORTED_TARGET taglib)
# 3.35 introduced INSERT ... RETURNING, which the library schema relies on.
find_package(SQLite3 3.35 REQUIRED)
find_package(Threads REQUIRED)

# --- Header-only / small libraries via FetchContent --------------------------
# miniaudio: single header, no CMake integration wanted (SOURCE_SUBDIR points nowhere)
# Pinned to commits, not mutable tags: a tag can be moved, a commit cannot.
FetchContent_Declare(miniaudio
    GIT_REPOSITORY https://github.com/mackron/miniaudio.git
    GIT_TAG        2da2b23eb2fc2966e76196b7dce98766e219c257 # 0.11.22
    SOURCE_SUBDIR  _no_cmake_here)
FetchContent_Declare(readerwriterqueue
    GIT_REPOSITORY https://github.com/cameron314/readerwriterqueue.git
    GIT_TAG        8e7627d18c2108aca178888d88514179899a044f # v1.0.6
    EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(miniaudio readerwriterqueue)

if(CADENCE_BUILD_TESTS)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        9827c148c397289df17d3967692619a198032a24 # v3.7.1
        EXCLUDE_FROM_ALL
        FIND_PACKAGE_ARGS 3)
    FetchContent_MakeAvailable(Catch2)
endif()

if(CADENCE_BUILD_APP)
    set(CADENCE_QT_MIN_VERSION 6.8 CACHE STRING "Minimum Qt version")
    find_package(Qt6 ${CADENCE_QT_MIN_VERSION} REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Concurrent
                 Network Widgets DBus
                 OPTIONAL_COMPONENTS LinguistTools)
    qt_standard_project_setup(REQUIRES ${CADENCE_QT_MIN_VERSION})

    # QtKeychain stores the ListenBrainz token in the system keychain. It needs ECM's CMake
    # modules at configure time, so both are fetched at pinned commits (like miniaudio).
    FetchContent_Declare(ECM
        GIT_REPOSITORY https://github.com/KDE/extra-cmake-modules.git
        GIT_TAG        9e8d5c750815489fac0e822b1b42eb21862f40ff
        SOURCE_SUBDIR  _no_cmake_here)
    FetchContent_Declare(qtkeychain
        GIT_REPOSITORY https://github.com/frankosterfeld/qtkeychain.git
        GIT_TAG        bf15b9a9ecec13f9edc3792ff49e537c7e15bb89
        SOURCE_SUBDIR  _no_cmake_here)
    FetchContent_MakeAvailable(ECM qtkeychain)
    list(APPEND CMAKE_MODULE_PATH "${ecm_SOURCE_DIR}/modules")
    set(BUILD_WITH_QT5 OFF CACHE BOOL "" FORCE)
    set(BUILD_TRANSLATIONS OFF CACHE BOOL "" FORCE)
    set(BUILD_TEST_APPLICATION OFF CACHE BOOL "" FORCE)
    set(BUILD_QTQUICK_DEMO OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    # QtKeychain adds its own autotest when BUILD_TESTING is on; keep it out of our build.
    # The cache entry must be OFF as well: qtkeychain calls include(CTest) with an older policy,
    # which would otherwise turn a normal OFF back into ON and register a keyring test.
    if(DEFINED BUILD_TESTING)
        set(_cadence_build_testing_defined TRUE)
        set(_cadence_build_testing ${BUILD_TESTING})
    endif()
    set(BUILD_TESTING OFF)
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
    add_subdirectory("${qtkeychain_SOURCE_DIR}" "${qtkeychain_BINARY_DIR}")
    if(_cadence_build_testing_defined)
        set(BUILD_TESTING ${_cadence_build_testing} CACHE BOOL "" FORCE)
        set(BUILD_TESTING ${_cadence_build_testing})
        unset(_cadence_build_testing_defined)
        unset(_cadence_build_testing)
    else()
        unset(BUILD_TESTING CACHE)
        unset(BUILD_TESTING)
    endif()
endif()
