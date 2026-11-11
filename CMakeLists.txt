cmake_minimum_required(VERSION 3.21)
project(wavepanel-qt VERSION 0.14.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

include(GNUInstallDirs)

option(WAVEPANEL_WAYLAND "Wayland podrška (wlr-layer-shell preko LayerShellQt)" ON)
option(WAVEPANEL_X11 "X11 podrška (dock prozor + _NET_WM_STRUT preko xcb)" ON)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Qml Quick DBus Svg Network)
find_package(PkgConfig REQUIRED)

# toml++ (Arch: tomlplusplus)
find_package(tomlplusplus QUIET)
if(NOT tomlplusplus_FOUND)
    pkg_check_modules(TOMLPP REQUIRED IMPORTED_TARGET tomlplusplus)
    add_library(tomlplusplus::tomlplusplus ALIAS PkgConfig::TOMLPP)
endif()

set(SOURCES
    src/main.cpp
    src/app.cpp src/app.h
    src/config.cpp src/config.h
    src/theme.cpp src/theme.h
    src/panelwindow.cpp src/panelwindow.h
    src/popupwindow.cpp src/popupwindow.h
    src/process.cpp src/process.h
    src/windows.cpp src/windows.h
    src/apps.cpp src/apps.h
    src/state.cpp src/state.h
    src/configedit.cpp src/configedit.h
    src/settings.cpp src/settings.h
    src/services.cpp src/services.h
    src/keyboard.cpp src/keyboard.h
    src/tray.cpp src/tray.h
    src/wmsetup.cpp src/wmsetup.h
    src/desktopentry.cpp src/desktopentry.h
    src/iconprovider.cpp src/iconprovider.h
    src/platform/platform.cpp src/platform/platform.h
    resources.qrc
)

add_executable(wavepanel-qt ${SOURCES})
target_compile_definitions(wavepanel-qt PRIVATE
    WAVEPANEL_VERSION="${PROJECT_VERSION}"
    WAVEPANEL_DATADIR="${CMAKE_INSTALL_FULL_DATADIR}/wavepanel-qt"
    QT_NO_CAST_FROM_ASCII_IN_URL
)
target_compile_options(wavepanel-qt PRIVATE -Wall -Wextra)
target_link_libraries(wavepanel-qt PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::DBus Qt6::Svg Qt6::Network
    tomlplusplus::tomlplusplus
)

if(WAVEPANEL_WAYLAND)
    find_package(LayerShellQt REQUIRED)
    # spisak prozora: wlr-foreign-toplevel-management preko sopstvene veze (libwayland-client)
    pkg_check_modules(WAYLAND_CLIENT REQUIRED IMPORTED_TARGET wayland-client)
    find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
    set(PROTO_XML ${CMAKE_SOURCE_DIR}/protocols/wlr-foreign-toplevel-management-unstable-v1.xml)
    set(PROTO_H ${CMAKE_BINARY_DIR}/wlr-foreign-toplevel-management-unstable-v1-client-protocol.h)
    set(PROTO_C ${CMAKE_BINARY_DIR}/wlr-foreign-toplevel-management-unstable-v1-protocol.c)
    add_custom_command(OUTPUT ${PROTO_H} COMMAND ${WAYLAND_SCANNER} client-header ${PROTO_XML} ${PROTO_H}
                       DEPENDS ${PROTO_XML} VERBATIM)
    add_custom_command(OUTPUT ${PROTO_C} COMMAND ${WAYLAND_SCANNER} private-code ${PROTO_XML} ${PROTO_C}
                       DEPENDS ${PROTO_XML} VERBATIM)
    set_source_files_properties(${PROTO_C} ${PROTO_H} PROPERTIES SKIP_AUTOMOC ON GENERATED ON)
    target_sources(wavepanel-qt PRIVATE src/platform/wayland_layer.cpp src/platform/wayland_windows.cpp
                   ${PROTO_C} ${PROTO_H})
    target_include_directories(wavepanel-qt PRIVATE ${CMAKE_BINARY_DIR})
    target_link_libraries(wavepanel-qt PRIVATE LayerShellQt::Interface PkgConfig::WAYLAND_CLIENT)
    target_compile_definitions(wavepanel-qt PRIVATE
        WAVEPANEL_HAVE_WAYLAND
        LAYERSHELLQT_MAJOR=${LayerShellQt_VERSION_MAJOR})
    message(STATUS "Wayland: LayerShellQt ${LayerShellQt_VERSION}")
endif()

if(WAVEPANEL_X11)
    pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb xcb-xinput xcb-xkb)
    target_sources(wavepanel-qt PRIVATE src/platform/x11_dock.cpp src/platform/x11_windows.cpp src/platform/x11_superkey.cpp
                   src/platform/x11_keyboard.cpp)
    target_link_libraries(wavepanel-qt PRIVATE PkgConfig::XCB)
    target_compile_definitions(wavepanel-qt PRIVATE WAVEPANEL_HAVE_X11)
endif()

install(TARGETS wavepanel-qt RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES README.md DESTINATION ${CMAKE_INSTALL_DOCDIR})
# mesto za teme koje dele svi korisnici sistema
install(DIRECTORY DESTINATION ${CMAKE_INSTALL_DATADIR}/wavepanel-qt/themes)
