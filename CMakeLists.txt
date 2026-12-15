cmake_minimum_required(VERSION 3.21)

project(Rilfin VERSION 0.3.2 LANGUAGES CXX)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Gui
    Network
    Qml
    Quick
    Svg
    DBus
    WebSockets
)
find_package(MpvQt REQUIRED)

qt_standard_project_setup()

add_library(rilfin_core STATIC
    src/core/apiclient.cpp
    src/core/apiclient.h
    src/core/authmanager.cpp
    src/core/authmanager.h
    src/core/chapters.cpp
    src/core/chapters.h
    src/core/configstore.cpp
    src/core/configstore.h
    src/core/detailcontroller.cpp
    src/core/detailcontroller.h
    src/core/homecontroller.cpp
    src/core/homecontroller.h
    src/core/librarycontroller.cpp
    src/core/librarycontroller.h
    src/core/liveupdates.cpp
    src/core/liveupdates.h
    src/core/mediasegments.cpp
    src/core/mediasegments.h
    src/core/paths.cpp
    src/core/paths.h
    src/core/personcontroller.cpp
    src/core/personcontroller.h
    src/core/playbackoptions.cpp
    src/core/playbackoptions.h
    src/core/playbacksources.cpp
    src/core/playbacksources.h
    src/core/remotesubtitles.cpp
    src/core/remotesubtitles.h
    src/core/playlistcontroller.cpp
    src/core/playlistcontroller.h
    src/core/playlistqueue.cpp
    src/core/playlistqueue.h
    src/core/playbackprofiles.cpp
    src/core/playbackprofiles.h
    src/core/searchcontroller.cpp
    src/core/searchcontroller.h
    src/core/seasonutils.cpp
    src/core/seasonutils.h
    src/core/settingscontroller.cpp
    src/core/settingscontroller.h
    src/core/themepalette.cpp
    src/core/themepalette.h
    src/core/trickplay.cpp
    src/core/trickplay.h
    src/images/imagecache.cpp
    src/images/imagecache.h
    src/models/latestrowsmodel.cpp
    src/models/latestrowsmodel.h
    src/models/mediaitem.cpp
    src/models/mediaitem.h
    src/models/mediaitemmodel.cpp
    src/models/mediaitemmodel.h
)

target_link_libraries(rilfin_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::WebSockets
)

target_include_directories(rilfin_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_compile_definitions(rilfin_core PUBLIC
    RILFIN_VERSION="${PROJECT_VERSION}"
)

qt_add_executable(rilfin
    src/main.cpp
    src/app/backend.cpp
    src/app/backend.h
    src/app/mpriscontroller.cpp
    src/app/mpriscontroller.h
    src/app/testcontrol.cpp
    src/app/testcontrol.h
    src/core/playbackcontroller.cpp
    src/core/playbackcontroller.h
    src/player/mpvitem.cpp
    src/player/mpvitem.h
    src/images/imageprovider.cpp
    src/images/iconprovider.cpp
    src/images/iconprovider.h
    src/images/imageprovider.h
    src/images/imageurl.cpp
    src/images/imageurl.h
)

target_link_libraries(rilfin PRIVATE
    rilfin_core
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::Svg
    Qt6::DBus
    MpvQt::MpvQt
)

set_source_files_properties(qml/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)
set_source_files_properties(qml/RilfinTime.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(rilfin
    URI Rilfin
    VERSION 1.0
    RESOURCE_PREFIX /qt/qml
    RESOURCES
        qml/assets/brand/rilfin-logo.svg
        qml/assets/brand/rilfin-mark.svg
        qml/assets/icons/phosphor/arrow-clockwise.svg
        qml/assets/icons/phosphor/arrow-counter-clockwise.svg
        qml/assets/icons/phosphor/arrow-left.svg
        qml/assets/icons/phosphor/arrow-right.svg
        qml/assets/icons/phosphor/book-open-fill.svg
        qml/assets/icons/phosphor/book-open.svg
        qml/assets/icons/phosphor/check.svg
        qml/assets/icons/phosphor/chevron-down.svg
        qml/assets/icons/phosphor/chevron-left.svg
        qml/assets/icons/phosphor/chevron-right.svg
        qml/assets/icons/phosphor/chevron-up.svg
        qml/assets/icons/phosphor/clock.svg
        qml/assets/icons/phosphor/corners-in.svg
        qml/assets/icons/phosphor/corners-out.svg
        qml/assets/icons/phosphor/dots-three.svg
        qml/assets/icons/phosphor/film-reel.svg
        qml/assets/icons/phosphor/funnel.svg
        qml/assets/icons/phosphor/film-slate-fill.svg
        qml/assets/icons/phosphor/film-slate.svg
        qml/assets/icons/phosphor/film-strip.svg
        qml/assets/icons/phosphor/folder-fill.svg
        qml/assets/icons/phosphor/folder.svg
        qml/assets/icons/phosphor/gear-six-fill.svg
        qml/assets/icons/phosphor/gear-six.svg
        qml/assets/icons/phosphor/ghost-fill.svg
        qml/assets/icons/phosphor/ghost.svg
        qml/assets/icons/phosphor/globe-hemisphere-west-fill.svg
        qml/assets/icons/phosphor/globe-hemisphere-west.svg
        qml/assets/icons/phosphor/heart-fill.svg
        qml/assets/icons/phosphor/heart.svg
        qml/assets/icons/phosphor/house-fill.svg
        qml/assets/icons/phosphor/house.svg
        qml/assets/icons/phosphor/image-fill.svg
        qml/assets/icons/phosphor/image.svg
        qml/assets/icons/phosphor/info.svg
        qml/assets/icons/phosphor/list.svg
        qml/assets/icons/phosphor/magnifying-glass-fill.svg
        qml/assets/icons/phosphor/magnifying-glass.svg
        qml/assets/icons/phosphor/mask-happy-fill.svg
        qml/assets/icons/phosphor/mask-happy.svg
        qml/assets/icons/phosphor/monitor-play-fill.svg
        qml/assets/icons/phosphor/monitor-play.svg
        qml/assets/icons/phosphor/music-notes-fill.svg
        qml/assets/icons/phosphor/music-notes.svg
        qml/assets/icons/phosphor/pause-fill.svg
        qml/assets/icons/phosphor/pause.svg
        qml/assets/icons/phosphor/play-fill.svg
        qml/assets/icons/phosphor/play.svg
        qml/assets/icons/phosphor/playlist-fill.svg
        qml/assets/icons/phosphor/playlist.svg
        qml/assets/icons/phosphor/popcorn-fill.svg
        qml/assets/icons/phosphor/popcorn.svg
        qml/assets/icons/phosphor/question.svg
        qml/assets/icons/phosphor/queue-fill.svg
        qml/assets/icons/phosphor/queue.svg
        qml/assets/icons/phosphor/repeat-once.svg
        qml/assets/icons/phosphor/repeat.svg
        qml/assets/icons/phosphor/shuffle.svg
        qml/assets/icons/phosphor/skip-back.svg
        qml/assets/icons/phosphor/skip-forward.svg
        qml/assets/icons/phosphor/sparkle-fill.svg
        qml/assets/icons/phosphor/sparkle.svg
        qml/assets/icons/phosphor/speaker-high.svg
        qml/assets/icons/phosphor/speaker-x.svg
        qml/assets/icons/phosphor/squares-four-fill.svg
        qml/assets/icons/phosphor/squares-four.svg
        qml/assets/icons/phosphor/stack-fill.svg
        qml/assets/icons/phosphor/stack.svg
        qml/assets/icons/phosphor/star-fill.svg
        qml/assets/icons/phosphor/star.svg
        qml/assets/icons/phosphor/subtitles.svg
        qml/assets/icons/phosphor/sword-fill.svg
        qml/assets/icons/phosphor/sword.svg
        qml/assets/icons/phosphor/television-simple-fill.svg
        qml/assets/icons/phosphor/television-simple.svg
        qml/assets/icons/phosphor/thumbs-down.svg
        qml/assets/icons/phosphor/thumbs-up.svg
        qml/assets/icons/phosphor/translate-fill.svg
        qml/assets/icons/phosphor/translate.svg
        qml/assets/icons/phosphor/x.svg
        qml/assets/icons/phosphor/LICENSE
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/RilfinTime.qml
        qml/components/CrossFadeImage.qml
        qml/components/EpisodeRow.qml
        qml/components/FieldLabel.qml
        qml/components/HeroBanner.qml
        qml/components/Icon.qml
        qml/components/MediaGrid.qml
        qml/components/MediaRow.qml
        qml/components/MediaTile.qml
        qml/components/NavRail.qml
        qml/components/PlayerOverlay.qml
        qml/components/SeekBar.qml
        qml/components/RilfinButton.qml
        qml/components/RilfinTextField.qml
        qml/components/ResumeDialog.qml
        qml/components/Skeleton.qml
        qml/components/WheelScroller.qml
        qml/screens/DetailScreen.qml
        qml/screens/FavoritesScreen.qml
        qml/screens/HomeScreen.qml
        qml/screens/LibraryScreen.qml
        qml/screens/LoginScreen.qml
        qml/screens/PersonScreen.qml
        qml/screens/PlaylistScreen.qml
        qml/screens/PlaylistsScreen.qml
        qml/screens/PlaceholderScreen.qml
        qml/screens/SearchScreen.qml
        qml/screens/SettingsScreen.qml
)

option(RILFIN_BUILD_TESTS "Build Rilfin live tests" OFF)

if(RILFIN_BUILD_TESTS)
    add_executable(rilfin_auth_live_test tests/auth_live.cpp)
    target_link_libraries(rilfin_auth_live_test PRIVATE rilfin_core)

    add_executable(rilfin_home_live_test tests/home_live.cpp)
    target_link_libraries(rilfin_home_live_test PRIVATE rilfin_core)

    add_executable(rilfin_auth_seed tests/auth_seed.cpp)
    target_link_libraries(rilfin_auth_seed PRIVATE rilfin_core)

    add_executable(rilfin_detail_live_test tests/detail_live.cpp)
    target_link_libraries(rilfin_detail_live_test PRIVATE rilfin_core)

    add_executable(rilfin_features_live_test tests/features_live.cpp)
    target_link_libraries(rilfin_features_live_test PRIVATE rilfin_core)

    add_executable(rilfin_person_live_test tests/person_live.cpp)
    target_link_libraries(rilfin_person_live_test PRIVATE rilfin_core)

    add_executable(rilfin_segments_test tests/segments_test.cpp)
    target_link_libraries(rilfin_segments_test PRIVATE rilfin_core)

    add_executable(rilfin_trickplay_test tests/trickplay_test.cpp)
    target_link_libraries(rilfin_trickplay_test PRIVATE rilfin_core)

    add_executable(rilfin_seasonutils_test tests/seasonutils_test.cpp)
    target_link_libraries(rilfin_seasonutils_test PRIVATE rilfin_core)

    add_executable(rilfin_mediaitem_test tests/mediaitem_test.cpp)
    target_link_libraries(rilfin_mediaitem_test PRIVATE rilfin_core)

    add_executable(rilfin_artwork_live_test tests/artwork_live.cpp)
    target_link_libraries(rilfin_artwork_live_test PRIVATE rilfin_core)

    add_executable(rilfin_theme_test tests/theme_test.cpp)
    target_link_libraries(rilfin_theme_test PRIVATE rilfin_core)

    add_executable(rilfin_playback_test tests/playback_test.cpp)
    target_link_libraries(rilfin_playback_test PRIVATE rilfin_core)

    add_executable(rilfin_playback_live_test tests/playback_live.cpp)
    target_link_libraries(rilfin_playback_live_test PRIVATE rilfin_core)

    add_executable(rilfin_playlists_live_test tests/playlists_live.cpp)
    target_link_libraries(rilfin_playlists_live_test PRIVATE rilfin_core)

    add_executable(rilfin_liveupdates_test tests/liveupdates_test.cpp)
    target_link_libraries(rilfin_liveupdates_test PRIVATE rilfin_core)

    add_executable(rilfin_liveupdates_live_test tests/liveupdates_live.cpp)
    target_link_libraries(rilfin_liveupdates_live_test PRIVATE rilfin_core)
endif()

install(TARGETS rilfin
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

configure_file(data/rilfin.desktop.in
    ${CMAKE_CURRENT_BINARY_DIR}/rilfin.desktop
    @ONLY
)

install(FILES ${CMAKE_CURRENT_BINARY_DIR}/rilfin.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
)

install(FILES data/icons/hicolor/scalable/apps/rilfin.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
)
