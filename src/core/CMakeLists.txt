add_library(cadence_core STATIC
    audio_device.cpp
    audio_engine.cpp
    crossfade.cpp
    cue.cpp
    decoder.cpp
    equalizer.cpp
    library_db.cpp
    logging.cpp
    m3u.cpp
    metadata.cpp
    miniaudio_impl.cpp
    segment_table.cpp
    smart_playlist.cpp
    spectrum.cpp
    waveform.cpp)
# GCC 14 at -O2 reports a false "maybe-uninitialized" for std::variant command payloads
# (every field has a default initializer). Clang does not need this; the code stays as-is.
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    set_source_files_properties(audio_engine.cpp PROPERTIES COMPILE_OPTIONS "-Wno-maybe-uninitialized")
endif()

target_include_directories(cadence_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(cadence_core PUBLIC CADENCE_VERSION="${PROJECT_VERSION}")
target_include_directories(cadence_core SYSTEM PRIVATE ${miniaudio_SOURCE_DIR})
target_link_libraries(cadence_core
    PUBLIC  cadence_options
    PRIVATE PkgConfig::FFMPEG PkgConfig::TAGLIB SQLite::SQLite3 readerwriterqueue Threads::Threads ${CMAKE_DL_LIBS})
# miniaudio.h is only needed inside the library
