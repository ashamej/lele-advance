cmake_minimum_required(VERSION 3.21)
project(LelePulse VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Multimedia
    Sql
    Concurrent
    Svg
)

find_package(Qt6 QUIET COMPONENTS Test)

set(CORE_SOURCES
    src/core/models/track.h
    src/core/models/track.cpp
    src/core/models/playlist.h
    src/core/structures/doublylinkedlist.h
    src/core/structures/tracktrieindex.h
    src/core/structures/tracktrieindex.cpp
    src/core/storage/irepository.h
    src/core/storage/databasemanager.h
    src/core/storage/databasemanager.cpp
    src/core/metadata/localmetadatareader.h
    src/core/metadata/localmetadatareader.cpp
    src/core/metadata/covercache.h
    src/core/metadata/covercache.cpp
    src/core/metadata/locallibrarymanager.h
    src/core/metadata/locallibrarymanager.cpp
    src/core/lyrics/lyricparser.h
    src/core/lyrics/lyricparser.cpp
    src/core/playback/playqueue.h
    src/core/playback/playqueue.cpp
    src/core/playback/playbackcontroller.h
    src/core/playback/playbackcontroller.cpp
    src/core/playlist/playlistmanager.h
    src/core/playlist/playlistmanager.cpp
    src/core/diagnostics/crashlogger.h
    src/core/diagnostics/crashlogger.cpp
)

set(UI_SOURCES
    src/ui/theme/thememanager.h
    src/ui/theme/thememanager.cpp
    src/ui/theme/rippleoverlay.h
    src/ui/theme/rippleoverlay.cpp
    src/ui/widgets/styledecorator.h
    src/ui/widgets/styledecorator.cpp
    src/ui/widgets/baemotionsprite.h
    src/ui/widgets/baemotionsprite.cpp
    src/ui/widgets/mascotcompanionwidget.h
    src/ui/widgets/mascotcompanionwidget.cpp
    src/ui/widgets/splashintrowidget.h
    src/ui/widgets/splashintrowidget.cpp
    src/ui/widgets/clickablebarslider.h
    src/ui/widgets/clickablebarslider.cpp
    src/ui/widgets/toastbanner.h
    src/ui/widgets/toastbanner.cpp
    src/ui/widgets/topbarwidget.h
    src/ui/widgets/topbarwidget.cpp
    src/ui/widgets/sidebarwidget.h
    src/ui/widgets/sidebarwidget.cpp
    src/ui/widgets/playerdockwidget.h
    src/ui/widgets/playerdockwidget.cpp
    src/ui/pages/librarypage.h
    src/ui/pages/librarypage.cpp
    src/ui/pages/playlistpage.h
    src/ui/pages/playlistpage.cpp
    src/ui/pages/nowplayingoverlay.h
    src/ui/pages/nowplayingoverlay.cpp
    src/ui/dialogs/playlistdialog.h
    src/ui/dialogs/playlistdialog.cpp
    src/ui/dialogs/dbsettingsdialog.h
    src/ui/dialogs/dbsettingsdialog.cpp
    src/ui/dialogs/diagnosticsdialog.h
    src/ui/dialogs/diagnosticsdialog.cpp
    src/ui/mainwindow.h
    src/ui/mainwindow.cpp
)

add_library(lele_core STATIC ${CORE_SOURCES})
target_include_directories(lele_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(lele_core PUBLIC
    Qt6::Core
    Qt6::Gui
    Qt6::Multimedia
    Qt6::Sql
    Qt6::Concurrent
)

if(WIN32)
    target_compile_definitions(lele_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(lele_core PUBLIC dbghelp)
endif()

set(APP_ICON_RC "")
if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/app_icon.rc")
    set(APP_ICON_RC "${CMAKE_CURRENT_SOURCE_DIR}/assets/app_icon.rc")
endif()

add_executable(LelePulse WIN32
    src/main.cpp
    ${UI_SOURCES}
    assets/resources.qrc
    ${APP_ICON_RC}
)

target_include_directories(LelePulse PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(LelePulse PRIVATE
    lele_core
    Qt6::Widgets
    Qt6::Svg
)

if(MSVC)
    target_compile_options(LelePulse PRIVATE /utf-8)
    target_compile_options(lele_core PRIVATE /utf-8)
endif()

if(Qt6Test_FOUND)
    enable_testing()
    add_executable(test_core
        tests/unit/test_core.cpp
    )
    target_include_directories(test_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(test_core PRIVATE
        lele_core
        Qt6::Widgets
        Qt6::Test
    )
    add_test(NAME test_core COMMAND test_core)

    add_executable(test_ui
        tests/unit/test_ui.cpp
        ${UI_SOURCES}
        assets/resources.qrc
    )
    target_include_directories(test_ui PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(test_ui PRIVATE
        lele_core
        Qt6::Widgets
        Qt6::Svg
        Qt6::Test
    )
    add_test(NAME test_ui COMMAND test_ui)
endif()
