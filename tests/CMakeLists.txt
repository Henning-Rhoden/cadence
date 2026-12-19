if(CADENCE_BUILD_APP)
    set(CMAKE_AUTOMOC ON)
endif()

add_executable(cadence_tests
    test_ring.cpp
    test_m3u.cpp
    test_cue.cpp
    test_library_db.cpp
    test_schema.cpp
    test_parser_robustness.cpp
    test_waveform.cpp
    test_decoder.cpp
    test_segment.cpp
    test_smart_playlist.cpp
    test_equalizer.cpp
    test_crossfade.cpp
    test_metadata.cpp
    test_spectrum.cpp
    test_audio_engine.cpp
    test_logging.cpp)
target_include_directories(cadence_tests PRIVATE ${CMAKE_SOURCE_DIR}/src/app ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cadence_tests PRIVATE cadence_core Catch2::Catch2WithMain SQLite::SQLite3)

if(CADENCE_BUILD_APP)
    target_sources(cadence_tests PRIVATE
        test_queue_model.cpp
        test_navigation.cpp
        test_playlist_model.cpp
        test_library_model.cpp
        test_player_controller.cpp
        test_session.cpp
        test_tag_editor.cpp
        test_scrobbler.cpp
        test_online_metadata.cpp
        test_podcast_controller.cpp
        test_sleep_timer.cpp
        test_playback_settings.cpp
        test_engine_errors.cpp
        test_radio_controller.cpp)
    target_compile_definitions(cadence_tests PRIVATE CADENCE_VERSION="${PROJECT_VERSION}")
    target_link_libraries(cadence_tests PRIVATE cadence_app)
endif()

include(CTest)
include(Catch)
catch_discover_tests(cadence_tests)
