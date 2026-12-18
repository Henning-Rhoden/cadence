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
    test_navigation.cpp
    test_smart_playlist.cpp
    test_equalizer.cpp
    test_crossfade.cpp
    test_metadata.cpp
    test_spectrum.cpp
    test_audio_engine.cpp
    test_logging.cpp
    ${CMAKE_SOURCE_DIR}/src/app/queue_navigator.cpp)
target_include_directories(cadence_tests PRIVATE ${CMAKE_SOURCE_DIR}/src/app ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cadence_tests PRIVATE cadence_core Catch2::Catch2WithMain SQLite::SQLite3)

if(CADENCE_BUILD_APP)
    target_sources(cadence_tests PRIVATE
        test_queue_model.cpp
        test_playlist_model.cpp
        test_library_model.cpp
        test_player_controller.cpp
        test_session.cpp
        test_tag_editor.cpp
        ${CMAKE_SOURCE_DIR}/src/app/app_icon.cpp
        ${CMAKE_SOURCE_DIR}/src/app/queue_model.cpp
        ${CMAKE_SOURCE_DIR}/src/app/playlist_model.cpp
        ${CMAKE_SOURCE_DIR}/src/app/library_model.cpp
        ${CMAKE_SOURCE_DIR}/src/app/session_state.cpp
        ${CMAKE_SOURCE_DIR}/src/app/tag_editor.cpp
        ${CMAKE_SOURCE_DIR}/src/app/engine_errors.cpp
        ${CMAKE_SOURCE_DIR}/src/app/playback_settings.cpp
        ${CMAKE_SOURCE_DIR}/src/app/lyrics_controller.cpp
        ${CMAKE_SOURCE_DIR}/src/app/online_metadata.cpp
        ${CMAKE_SOURCE_DIR}/src/app/radio_controller.cpp
        ${CMAKE_SOURCE_DIR}/src/app/podcast_controller.cpp
        ${CMAKE_SOURCE_DIR}/src/app/scrobbler.cpp
        ${CMAKE_SOURCE_DIR}/src/app/player_controller.cpp
        ${CMAKE_SOURCE_DIR}/src/app/player_playlists.cpp
        ${CMAKE_SOURCE_DIR}/src/app/player_queue.cpp
        ${CMAKE_SOURCE_DIR}/src/app/player_settings.cpp
        ${CMAKE_SOURCE_DIR}/src/app/player_transport.cpp)
    target_compile_definitions(cadence_tests PRIVATE CADENCE_VERSION="${PROJECT_VERSION}")
    target_link_libraries(cadence_tests PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Concurrent Qt6::Network)
endif()

include(CTest)
include(Catch)
catch_discover_tests(cadence_tests)
