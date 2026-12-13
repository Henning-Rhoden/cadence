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
                 Network Widgets
                 OPTIONAL_COMPONENTS DBus LinguistTools)
    qt_standard_project_setup(REQUIRES ${CADENCE_QT_MIN_VERSION})
endif()
