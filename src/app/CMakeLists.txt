set(CMAKE_AUTOMOC ON)

# The app code lives in a static library so the tests link the same objects instead of
# compiling a second copy of every source file.
qt_add_library(cadence_app STATIC
    app_icon.cpp app_icon.hpp
    device_manager.cpp device_manager.hpp
    sleep_timer.cpp sleep_timer.hpp
    player_controller.cpp player_controller.hpp
    player_library.cpp player_playlists.cpp player_queue.cpp
    player_settings.cpp player_transport.cpp
    queue_model.cpp queue_model.hpp
    queue_navigator.cpp queue_navigator.hpp
    playlist_model.cpp playlist_model.hpp
    library_model.cpp library_model.hpp
    library_watcher.cpp library_watcher.hpp
    cover_provider.cpp cover_provider.hpp
    cover_palette.cpp cover_palette.hpp
    engine_errors.cpp engine_errors.hpp
    net_util.cpp net_util.hpp
    playback_settings.cpp playback_settings.hpp
    lyrics_controller.cpp lyrics_controller.hpp
    online_metadata.cpp online_metadata.hpp
    radio_controller.cpp radio_controller.hpp
    podcast_controller.cpp podcast_controller.hpp
    scrobbler.cpp scrobbler.hpp
    tray_controller.cpp tray_controller.hpp
    session_state.cpp session_state.hpp
    tag_editor.cpp tag_editor.hpp
    waveform_item.cpp waveform_item.hpp)

set(CADENCE_QML_DIR ${CMAKE_SOURCE_DIR}/qml)
set(CADENCE_ICON_DIR ${CMAKE_SOURCE_DIR}/resources/icons)
set(QML_SRC Main.qml Theme.qml UiState.qml Keymap.qml components/Icon.qml components/IconButton.qml components/AppButton.qml components/AppSlider.qml
    components/PlayerBar.qml components/NowPlayingView.qml components/QueueView.qml components/LibraryView.qml
    components/Sidebar.qml components/SearchField.qml components/Toast.qml components/DevicePopup.qml
    components/LevelMeter.qml components/PlaylistsView.qml components/AboutDialog.qml
    components/PlaylistPicker.qml components/PlayButton.qml components/PageTitle.qml components/EmptyState.qml
    components/Pill.qml components/EqBars.qml components/AppHeader.qml components/RoundedImage.qml
    components/RatingStars.qml components/EqualizerDialog.qml components/SmartPlaylistsPanel.qml
    components/SmartPlaylistEditor.qml components/DarkComboBox.qml components/ContextMenu.qml
    components/TagEditDialog.qml components/LyricsDialog.qml components/RadioView.qml
    components/PodcastView.qml components/SettingsView.qml components/OnlineMetadataDialog.qml
    components/ShortcutsDialog.qml components/TrackInfoDialog.qml
    components/library/LibrarySortMenu.qml components/library/LibraryRootChips.qml
    components/library/LibraryEmptyState.qml components/library/LibrarySongRow.qml
    components/library/LibraryGroupCard.qml components/library/LibraryFolderRow.qml
    components/DuplicateDialog.qml
    components/playlists/PlaylistListRow.qml components/playlists/PlaylistTrackRow.qml
    components/smart/SmartRuleRow.qml)
set(ICON_NAMES play pause prev next shuffle repeat repeat-one volume volume-low mute search queue library
    cover speaker folder close plus playlist edit back info check disc sort grip radio podcast settings cadence
    cadence-2 cadence-3 cadence-4 cadence-5 duplicates)
set(QML_FILES_ABS)
foreach(f IN LISTS QML_SRC)
    set_source_files_properties(${CADENCE_QML_DIR}/${f} PROPERTIES QT_RESOURCE_ALIAS ${f})
    list(APPEND QML_FILES_ABS ${CADENCE_QML_DIR}/${f})
endforeach()
set(ICON_FILES_ABS)
foreach(i IN LISTS ICON_NAMES)
    set_source_files_properties(${CADENCE_ICON_DIR}/${i}.svg PROPERTIES QT_RESOURCE_ALIAS icons/${i}.svg)
    list(APPEND ICON_FILES_ABS ${CADENCE_ICON_DIR}/${i}.svg)
endforeach()
set_source_files_properties(${CADENCE_QML_DIR}/Theme.qml ${CADENCE_QML_DIR}/UiState.qml
    ${CADENCE_QML_DIR}/Keymap.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(cadence_app
    URI Cadence
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/Cadence
    QML_FILES ${QML_FILES_ABS}
    RESOURCES ${ICON_FILES_ABS})

target_compile_definitions(cadence_app PRIVATE CADENCE_VERSION="${PROJECT_VERSION}")
if(CADENCE_ENABLE_TEST_HOOKS)
    target_compile_definitions(cadence_app PRIVATE CADENCE_ENABLE_TEST_HOOKS)
endif()
target_include_directories(cadence_app PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(cadence_app PUBLIC cadence_core cadence_options
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::Concurrent Qt6::Network Qt6::Widgets
    qt6keychain)

if(CADENCE_ENABLE_MPRIS AND TARGET Qt6::DBus AND UNIX AND NOT APPLE)
    target_sources(cadence_app PRIVATE mpris.cpp mpris.hpp)
    target_compile_definitions(cadence_app PRIVATE CADENCE_HAS_MPRIS)
    target_link_libraries(cadence_app PUBLIC Qt6::DBus)
    set(CADENCE_MPRIS_ENABLED TRUE)
endif()

qt_add_executable(cadence main.cpp)
target_compile_definitions(cadence PRIVATE CADENCE_VERSION="${PROJECT_VERSION}")
if(CADENCE_ENABLE_TEST_HOOKS)
    target_compile_definitions(cadence PRIVATE CADENCE_ENABLE_TEST_HOOKS)
endif()
if(CADENCE_MPRIS_ENABLED)
    # main.cpp owns the MPRIS bridge; without the define the executable skipped registering it.
    target_compile_definitions(cadence PRIVATE CADENCE_HAS_MPRIS)
endif()
target_include_directories(cadence PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# The QML module lives in a static library, so its plugin and the Q_IMPORT_PLUGIN stub must be
# linked explicitly; otherwise the module resources and types are never registered.
target_link_libraries(cadence PRIVATE cadence_app cadence_appplugin cadence_appplugin_init)
qt_import_qml_plugins(cadence)

# --- translations ------------------------------------------------------------
# Source strings are German; translations/ holds the .ts catalogs. lrelease runs at build time
# and the .qm files end up in the binary's Qt resource system under /i18n.
set(CADENCE_TS_FILES ${CMAKE_SOURCE_DIR}/translations/cadence_en.ts)
if(TARGET Qt6::lrelease AND COMMAND qt_add_lrelease)
    qt_add_lrelease(cadence TS_FILES ${CADENCE_TS_FILES} QM_FILES_OUTPUT_VARIABLE cadence_qm_files)
elseif(TARGET Qt6::lrelease)
    # Qt without the LinguistTools CMake package: compile the catalog manually.
    set(cadence_qm_files ${CMAKE_CURRENT_BINARY_DIR}/cadence_en.qm)
    add_custom_command(OUTPUT ${cadence_qm_files}
        COMMAND Qt6::lrelease -silent ${CADENCE_TS_FILES} -qm ${cadence_qm_files}
        DEPENDS ${CADENCE_TS_FILES}
        COMMENT "lrelease translations/cadence_en.ts"
        VERBATIM)
endif()

if(cadence_qm_files)
    # Fixed alias so the catalog is always at :/i18n/<name>.qm, independent of its build path.
    set_source_files_properties(${cadence_qm_files} PROPERTIES QT_RESOURCE_ALIAS cadence_en.qm)
    qt_add_resources(cadence "i18n"
        PREFIX "/i18n"
        FILES ${cadence_qm_files})
endif()

include(GNUInstallDirs)
install(TARGETS cadence RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_SOURCE_DIR}/packaging/cadence.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${CMAKE_SOURCE_DIR}/resources/icons/cadence.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES ${CMAKE_SOURCE_DIR}/LICENSE ${CMAKE_SOURCE_DIR}/NOTICE.md
              ${CMAKE_SOURCE_DIR}/README.md ${CMAKE_SOURCE_DIR}/README.en.md
        DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/cadence)
install(DIRECTORY ${CMAKE_SOURCE_DIR}/docs DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/cadence)

if(CADENCE_BUNDLE_QT AND COMMAND qt_generate_deploy_qml_app_script AND UNIX AND NOT APPLE)
    qt_generate_deploy_qml_app_script(
        TARGET cadence
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR)
    install(SCRIPT ${deploy_script})
endif()
