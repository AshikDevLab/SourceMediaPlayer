cmake_minimum_required(VERSION 3.24)

project(SourceMediaPlayer VERSION 1.0.0 LANGUAGES CXX)

set(SMP_APP_NAME "SourceMediaPlayer")
set(SMP_ORG_NAME "AisDevLab")
set(SMP_ORG_DOMAIN "aisdevlab.org")
set(SMP_APP_ID "org.aisdevlab.SourceMediaPlayer" CACHE STRING "Application desktop/bundle ID")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Concurrent
    Gui
    Network
    Quick
    QuickControls2
    OpenGL
    Test
)
if(UNIX AND NOT APPLE)
    find_package(Qt6 6.5 QUIET COMPONENTS DBus)
endif()
find_package(PkgConfig REQUIRED)
if(WIN32)
    find_path(MPV_INCLUDE_DIR mpv/client.h REQUIRED)
    find_library(MPV_LIBRARY NAMES mpv libmpv REQUIRED)
    add_library(smp_mpv INTERFACE)
    target_include_directories(smp_mpv INTERFACE "${MPV_INCLUDE_DIR}")
    target_link_libraries(smp_mpv INTERFACE "${MPV_LIBRARY}")
else()
    pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)
    add_library(smp_mpv ALIAS PkgConfig::MPV)
endif()
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET
    libavformat
    libavcodec
    libavutil
    libswscale
)
pkg_check_modules(SQLITE3 REQUIRED IMPORTED_TARGET sqlite3)
if(UNIX AND NOT APPLE)
    pkg_check_modules(X11 IMPORTED_TARGET x11)
endif()

qt_standard_project_setup(REQUIRES 6.5)

function(smp_enable_strict_warnings target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(smp_engine STATIC
    src/engine/FilterBuilder.hpp
    src/engine/FilterBuilder.cpp
    src/engine/MpvTypes.hpp
    src/engine/MpvController.hpp
    src/engine/MpvController.cpp
    src/engine/VideoSurface.hpp
    src/engine/VideoSurface.cpp
)

target_include_directories(smp_engine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(smp_engine PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Quick
    Qt6::OpenGL
    smp_mpv
)

smp_enable_strict_warnings(smp_engine)

add_library(smp_library STATIC
    src/library/LibraryParser.hpp
    src/library/LibraryParser.cpp
    src/library/LibraryStore.hpp
    src/library/LibraryStore.cpp
    src/library/MediaScanner.hpp
    src/library/MediaScanner.cpp
    src/library/PlaylistModel.hpp
    src/library/PlaylistModel.cpp
    src/library/HistoryStore.hpp
    src/library/HistoryStore.cpp
)

target_include_directories(smp_library PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(smp_library PUBLIC
    Qt6::Core
    Qt6::Concurrent
    PRIVATE
    PkgConfig::SQLITE3
)

smp_enable_strict_warnings(smp_library)

add_library(smp_media STATIC
    src/media/AlbumArtProvider.hpp
    src/media/AlbumArtProvider.cpp
    src/media/ClipExporter.hpp
    src/media/ClipExporter.cpp
    src/media/FfmpegTypes.hpp
    src/media/MediaInspector.hpp
    src/media/MediaInspector.cpp
    src/media/StreamInspector.hpp
    src/media/StreamInspector.cpp
    src/media/SubtitleSearchService.hpp
    src/media/SubtitleSearchService.cpp
    src/media/ThumbnailExtractor.hpp
    src/media/ThumbnailExtractor.cpp
    src/media/ThumbnailProvider.hpp
    src/media/ThumbnailProvider.cpp
)

target_include_directories(smp_media PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(smp_media PUBLIC
    Qt6::Core
    Qt6::Concurrent
    Qt6::Gui
    Qt6::Network
    Qt6::Quick
    PkgConfig::FFMPEG
)

smp_enable_strict_warnings(smp_media)

add_library(smp_app STATIC
    src/app/HotkeyStore.hpp
    src/app/HotkeyStore.cpp
    src/app/MprisController.hpp
    src/app/MprisController.cpp
    src/app/SettingsStore.hpp
    src/app/SettingsStore.cpp
    src/app/SingleInstanceGuard.hpp
    src/app/SingleInstanceGuard.cpp
    src/app/WindowController.hpp
    src/app/WindowController.cpp
)

target_include_directories(smp_app PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(smp_app PUBLIC
    smp_engine
    smp_library
    Qt6::Core
    Qt6::Gui
    Qt6::Network
)

if(UNIX AND NOT APPLE AND TARGET Qt6::DBus)
    target_compile_definitions(smp_app PUBLIC SMP_HAS_DBUS=1)
    target_link_libraries(smp_app PUBLIC Qt6::DBus)
endif()

if(X11_FOUND)
    target_compile_definitions(smp_app PUBLIC SMP_HAS_X11=1)
    target_link_libraries(smp_app PRIVATE PkgConfig::X11)
endif()

if(WIN32)
    target_link_libraries(smp_app PRIVATE user32)
endif()

smp_enable_strict_warnings(smp_app)

qt_add_executable(sourcemediaplayer
    src/main.cpp
)

if(WIN32)
    target_sources(sourcemediaplayer PRIVATE resources/desktop/windows.rc)
    set_target_properties(sourcemediaplayer PROPERTIES WIN32_EXECUTABLE TRUE)
elseif(APPLE)
    set_target_properties(sourcemediaplayer PROPERTIES
        MACOSX_BUNDLE TRUE
        OUTPUT_NAME "SourceMediaPlayer"
        MACOSX_BUNDLE_BUNDLE_NAME "SourceMediaPlayer"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${SMP_APP_ID}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_ICON_FILE "AppIcon.icns"
    )
endif()

set_source_files_properties(qml/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_RESOURCE_ALIAS Theme.qml
)
set_source_files_properties(qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)
set_source_files_properties(qml/controls/HudButton.qml PROPERTIES QT_RESOURCE_ALIAS HudButton.qml)
set_source_files_properties(qml/controls/IconButton.qml PROPERTIES QT_RESOURCE_ALIAS IconButton.qml)
set_source_files_properties(qml/controls/TitleBar.qml PROPERTIES QT_RESOURCE_ALIAS TitleBar.qml)
set_source_files_properties(qml/controls/PlayerHud.qml PROPERTIES QT_RESOURCE_ALIAS PlayerHud.qml)
set_source_files_properties(qml/panels/PlaylistDrawer.qml PROPERTIES QT_RESOURCE_ALIAS PlaylistDrawer.qml)
set_source_files_properties(qml/panels/StudioDrawer.qml PROPERTIES QT_RESOURCE_ALIAS StudioDrawer.qml)
set_source_files_properties(qml/overlays/OpenUrlDialog.qml PROPERTIES QT_RESOURCE_ALIAS OpenUrlDialog.qml)
set_source_files_properties(qml/overlays/StatsHud.qml PROPERTIES QT_RESOURCE_ALIAS StatsHud.qml)
set_source_files_properties(qml/overlays/MusicView.qml PROPERTIES QT_RESOURCE_ALIAS MusicView.qml)
set_source_files_properties(qml/overlays/ClipExportDialog.qml PROPERTIES QT_RESOURCE_ALIAS ClipExportDialog.qml)
set_source_files_properties(qml/overlays/PreferencesDialog.qml PROPERTIES QT_RESOURCE_ALIAS PreferencesDialog.qml)
set_source_files_properties(qml/overlays/SubtitleSearchDialog.qml PROPERTIES QT_RESOURCE_ALIAS SubtitleSearchDialog.qml)
set_source_files_properties(qml/overlays/MediaInfoDialog.qml PROPERTIES QT_RESOURCE_ALIAS MediaInfoDialog.qml)
set_source_files_properties(qml/views/LibraryView.qml PROPERTIES QT_RESOURCE_ALIAS LibraryView.qml)

set(SMP_ICON_NAMES
    play pause prev next
    volume-high volume-low volume-mute
    subtitles audio loop bookmark stats playlist folder-open sliders
    camera scissors music library
    fullscreen fullscreen-exit
    pin mini minimize maximize restore close
    shuffle repeat trash
)
set(SMP_ICON_FILES "")
foreach(icon_name IN LISTS SMP_ICON_NAMES)
    set(icon_path "resources/icons/${icon_name}.svg")
    set_source_files_properties(${icon_path} PROPERTIES QT_RESOURCE_ALIAS "icons/${icon_name}.svg")
    list(APPEND SMP_ICON_FILES ${icon_path})
endforeach()

set_source_files_properties(resources/desktop/org.aisdevlab.SourceMediaPlayer.png PROPERTIES
    QT_RESOURCE_ALIAS icons/app-icon.png)
set_source_files_properties(resources/shaders/cinema_sharpen.glsl PROPERTIES
    QT_RESOURCE_ALIAS shaders/cinema_sharpen.glsl)
set_source_files_properties(resources/shaders/vivid_detail.glsl PROPERTIES
    QT_RESOURCE_ALIAS shaders/vivid_detail.glsl)

qt_add_qml_module(sourcemediaplayer
    URI SourceMediaPlayer
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/qml/SourceMediaPlayer"
    QML_FILES
        qml/Theme.qml
        qml/Main.qml
        qml/controls/HudButton.qml
        qml/controls/IconButton.qml
        qml/controls/TitleBar.qml
        qml/controls/PlayerHud.qml
        qml/panels/PlaylistDrawer.qml
        qml/panels/StudioDrawer.qml
        qml/overlays/OpenUrlDialog.qml
        qml/overlays/StatsHud.qml
        qml/overlays/MusicView.qml
        qml/overlays/ClipExportDialog.qml
        qml/overlays/PreferencesDialog.qml
        qml/overlays/SubtitleSearchDialog.qml
        qml/overlays/MediaInfoDialog.qml
        qml/views/LibraryView.qml
    RESOURCES
        ${SMP_ICON_FILES}
        resources/desktop/org.aisdevlab.SourceMediaPlayer.png
        resources/shaders/cinema_sharpen.glsl
        resources/shaders/vivid_detail.glsl
)

target_compile_definitions(sourcemediaplayer PRIVATE
    SMP_APP_NAME="${SMP_APP_NAME}"
    SMP_ORG_NAME="${SMP_ORG_NAME}"
    SMP_ORG_DOMAIN="${SMP_ORG_DOMAIN}"
    SMP_APP_ID="${SMP_APP_ID}"
    SMP_APP_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(sourcemediaplayer PRIVATE
    smp_app
    smp_engine
    smp_library
    smp_media
    Qt6::QuickControls2
)

smp_enable_strict_warnings(sourcemediaplayer)

enable_testing()

add_executable(test_mpv_types
    tests/test_mpv_types.cpp
)
target_link_libraries(test_mpv_types PRIVATE
    smp_engine
    Qt6::Test
)
smp_enable_strict_warnings(test_mpv_types)
add_test(NAME test_mpv_types COMMAND test_mpv_types)

add_executable(test_mpv_controller
    tests/test_mpv_controller.cpp
)
target_link_libraries(test_mpv_controller PRIVATE
    smp_engine
    Qt6::Test
)
smp_enable_strict_warnings(test_mpv_controller)
add_test(NAME test_mpv_controller COMMAND test_mpv_controller)
set_tests_properties(test_mpv_controller PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

add_executable(test_playlist_model
    tests/test_playlist_model.cpp
)
target_link_libraries(test_playlist_model PRIVATE
    smp_library
    Qt6::Test
)
smp_enable_strict_warnings(test_playlist_model)
add_test(NAME test_playlist_model COMMAND test_playlist_model)

add_executable(test_history_store
    tests/test_history_store.cpp
)
target_link_libraries(test_history_store PRIVATE
    smp_library
    Qt6::Test
)
smp_enable_strict_warnings(test_history_store)
add_test(NAME test_history_store COMMAND test_history_store)

add_executable(test_thumbnail_extractor
    tests/test_thumbnail_extractor.cpp
)
target_link_libraries(test_thumbnail_extractor PRIVATE
    smp_media
    Qt6::Test
)
smp_enable_strict_warnings(test_thumbnail_extractor)
add_test(NAME test_thumbnail_extractor COMMAND test_thumbnail_extractor)

add_executable(test_filter_builder
    tests/test_filter_builder.cpp
)
target_link_libraries(test_filter_builder PRIVATE
    smp_engine
    Qt6::Test
)
smp_enable_strict_warnings(test_filter_builder)
add_test(NAME test_filter_builder COMMAND test_filter_builder)

add_executable(test_clip_exporter
    tests/test_clip_exporter.cpp
)
target_link_libraries(test_clip_exporter PRIVATE
    smp_media
    Qt6::Test
)
smp_enable_strict_warnings(test_clip_exporter)
add_test(NAME test_clip_exporter COMMAND test_clip_exporter)

add_executable(test_app_services
    tests/test_app_services.cpp
)
target_link_libraries(test_app_services PRIVATE
    smp_app
    smp_engine
    smp_library
    Qt6::Test
)
smp_enable_strict_warnings(test_app_services)
add_test(NAME test_app_services COMMAND test_app_services)
set_tests_properties(test_app_services PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
)

add_executable(test_subtitle_search
    tests/test_subtitle_search.cpp
)
target_link_libraries(test_subtitle_search PRIVATE
    smp_media
    Qt6::Test
)
smp_enable_strict_warnings(test_subtitle_search)
add_test(NAME test_subtitle_search COMMAND test_subtitle_search)

add_executable(test_library_store
    tests/test_library_store.cpp
)
target_link_libraries(test_library_store PRIVATE
    smp_library
    Qt6::Test
)
smp_enable_strict_warnings(test_library_store)
add_test(NAME test_library_store COMMAND test_library_store)

add_executable(test_stream_inspector
    tests/test_stream_inspector.cpp
)
target_link_libraries(test_stream_inspector PRIVATE
    smp_media
    Qt6::Test
)
smp_enable_strict_warnings(test_stream_inspector)
add_test(NAME test_stream_inspector COMMAND test_stream_inspector)

include(GNUInstallDirs)

install(TARGETS sourcemediaplayer
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .
)

if(UNIX AND NOT APPLE)
    install(FILES resources/desktop/org.aisdevlab.SourceMediaPlayer.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications
    )
    install(FILES resources/desktop/org.aisdevlab.SourceMediaPlayer.png
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/512x512/apps
    )
    foreach(icon_size IN ITEMS 256 128 64 48)
        install(FILES resources/desktop/icons/${icon_size}x${icon_size}/org.aisdevlab.SourceMediaPlayer.png
            DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/${icon_size}x${icon_size}/apps
        )
    endforeach()
    install(FILES resources/desktop/org.aisdevlab.SourceMediaPlayer.metainfo.xml
        DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo
    )
endif()

set(CPACK_PACKAGE_NAME "sourcemediaplayer")
set(CPACK_PACKAGE_VENDOR "AisDevLab")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Flagship cross-platform GPU video and audiophile music player")
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_CONTACT "AISDevLab@protonmail.com")
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE")
set(CPACK_DEBIAN_PACKAGE_SECTION "video")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS
    "qml6-module-qtquick-controls, qml6-module-qtquick-layouts, qml6-module-qtquick-window, qml6-module-qtquick-effects, qml6-module-qtquick-dialogs, qml6-module-qtquick-templates"
)
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "ffmpeg")

if(WIN32)
    set(CPACK_GENERATOR "NSIS;ZIP")
elseif(APPLE)
    set(CPACK_GENERATOR "DragNDrop;ZIP")
else()
    set(CPACK_GENERATOR "DEB;TGZ")
endif()

include(CPack)
