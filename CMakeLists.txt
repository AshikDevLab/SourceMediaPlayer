cmake_minimum_required(VERSION 3.24)

project(SourceMediaPlayer VERSION 0.1.0 LANGUAGES CXX)

set(SMP_APP_NAME "SourceMediaPlayer")
set(SMP_ORG_NAME "AisDevLab")
set(SMP_ORG_DOMAIN "aisdevlab.org")
set(SMP_APP_ID "org.aisdevlab.SourceMediaPlayer")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS
    Core
    Concurrent
    Gui
    Quick
    QuickControls2
    OpenGL
    Test
)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

qt_standard_project_setup(REQUIRES 6.5)

function(smp_enable_strict_warnings target_name)
    if(MSVC)
        target_compile_options(${target_name} PRIVATE /W4)
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(smp_engine STATIC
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
    PkgConfig::MPV
)

smp_enable_strict_warnings(smp_engine)

add_library(smp_library STATIC
    src/library/MediaScanner.hpp
    src/library/MediaScanner.cpp
    src/library/PlaylistModel.hpp
    src/library/PlaylistModel.cpp
)

target_include_directories(smp_library PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(smp_library PUBLIC
    Qt6::Core
    Qt6::Concurrent
)

smp_enable_strict_warnings(smp_library)

qt_add_executable(sourcemediaplayer
    src/main.cpp
)

set_source_files_properties(qml/Theme.qml PROPERTIES
    QT_QML_SINGLETON_TYPE TRUE
    QT_RESOURCE_ALIAS Theme.qml
)
set_source_files_properties(qml/Main.qml PROPERTIES QT_RESOURCE_ALIAS Main.qml)
set_source_files_properties(qml/controls/HudButton.qml PROPERTIES QT_RESOURCE_ALIAS HudButton.qml)
set_source_files_properties(qml/controls/TitleBar.qml PROPERTIES QT_RESOURCE_ALIAS TitleBar.qml)
set_source_files_properties(qml/controls/PlayerHud.qml PROPERTIES QT_RESOURCE_ALIAS PlayerHud.qml)
set_source_files_properties(qml/panels/PlaylistDrawer.qml PROPERTIES QT_RESOURCE_ALIAS PlaylistDrawer.qml)
set_source_files_properties(qml/overlays/OpenUrlDialog.qml PROPERTIES QT_RESOURCE_ALIAS OpenUrlDialog.qml)

qt_add_qml_module(sourcemediaplayer
    URI SourceMediaPlayer
    VERSION 1.0
    QML_FILES
        qml/Theme.qml
        qml/Main.qml
        qml/controls/HudButton.qml
        qml/controls/TitleBar.qml
        qml/controls/PlayerHud.qml
        qml/panels/PlaylistDrawer.qml
        qml/overlays/OpenUrlDialog.qml
)

target_compile_definitions(sourcemediaplayer PRIVATE
    SMP_APP_NAME="${SMP_APP_NAME}"
    SMP_ORG_NAME="${SMP_ORG_NAME}"
    SMP_ORG_DOMAIN="${SMP_ORG_DOMAIN}"
    SMP_APP_ID="${SMP_APP_ID}"
    SMP_APP_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(sourcemediaplayer PRIVATE
    smp_engine
    smp_library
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
