cmake_minimum_required(VERSION 3.28)

project(musictag VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(QT_MIN_VERSION 6.6.0)
set(KF_MIN_VERSION 6.0.0)

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMQtDeclareLoggingCategory)
include(FeatureSummary)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 Widgets)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS
    CoreAddons
    I18n
    Config
    Crash
    Kirigami
    ItemModels
)

qt_standard_project_setup(REQUIRES 6.6)

add_executable(musictag
    src/main.cpp
    src/TagSet.cpp
    src/CoreHostClient.cpp
    src/FileTableModel.cpp
    src/ColumnController.cpp
    src/UndoCommands.cpp
    src/EditPanelController.cpp
    src/AlbumArtController.cpp
    src/LyricsController.cpp
    src/Application.cpp
)

kconfig_add_kcfg_files(musictag GENERATE_MOC kcfg/musictagsettings.kcfgc)

target_include_directories(musictag PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_features(musictag PRIVATE cxx_std_20)

qt_add_qml_module(musictag
    URI org.kde.musictag
    VERSION 1.0
    NO_PLUGIN
    QML_FILES
        qml/Main.qml
        qml/FileGrid.qml
        qml/EditPanel.qml
        qml/AlbumArtPane.qml
        qml/LyricsSearchPage.qml
        qml/SettingsPage.qml
)
# AOT-compiled QML references private Qt symbols, which makes RPM require
# Qt_X.Y_PRIVATE_API and blocks every Qt minor upgrade. Bytecode only avoids that.
set_target_properties(musictag PROPERTIES QT_QMLCACHEGEN_ARGUMENTS "--only-bytecode")

target_link_libraries(musictag PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Widgets
    KF6::CoreAddons
    KF6::I18n
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::Crash
    KF6::Kirigami
    KF6::ItemModels
)

target_compile_definitions(musictag PRIVATE
    MUSICTAG_CORE_HOST_PATH="${KDE_INSTALL_FULL_LIBDIR}/musictag/core-host/musictag-core")

install(TARGETS musictag ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})

install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/../packaging/fedora/org.kde.musictag.desktop
        DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/../packaging/fedora/org.kde.musictag.metainfo.xml
        DESTINATION ${KDE_INSTALL_METAINFODIR})
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/../packaging/fedora/org.kde.musictag.servicemenu.desktop
        RENAME org.kde.musictag.desktop
        DESTINATION ${KDE_INSTALL_DATADIR}/kio/servicemenus)
install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/icons/org.kde.musictag.svg
        DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/scalable/apps)

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
