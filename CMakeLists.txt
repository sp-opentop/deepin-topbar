cmake_minimum_required(VERSION 3.16)
project(deepin-topbar VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

find_package(Qt6 REQUIRED COMPONENTS Core DBus Gui Qml Quick)
find_package(DDEShell REQUIRED)
find_package(Dtk6 REQUIRED COMPONENTS Core DConfig)
find_package(PkgConfig REQUIRED)
pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb)
pkg_check_modules(X11 REQUIRED IMPORTED_TARGET x11 xrandr)

add_library(dde-topbar SHARED
    src/topbarpanel.h
    src/topbarpanel.cpp
    src/lunarcalendar.h
    src/lunarcalendar.cpp
    src/systemactions.h
    src/systemactions.cpp
    src/x11windowtracker.h
    src/x11windowtracker.cpp
    src/systemstatus.h
    src/systemstatus.cpp
    src/statusnotifierclient.h
    src/statusnotifierclient.cpp
    src/x11screenmetrics.h
    src/x11screenmetrics.cpp
)

target_include_directories(dde-topbar PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

set(DEEPIN_TOPBAR_PACKAGE_VERSION "1.0~beta")
set(DEEPIN_TOPBAR_DISPLAY_VERSION "1.0 beta")

target_compile_definitions(dde-topbar PRIVATE
    DEEPIN_TOPBAR_VERSION="${DEEPIN_TOPBAR_DISPLAY_VERSION}"
)

target_link_libraries(dde-topbar PRIVATE
    Dde::Shell
    Dtk6::Core
    Qt6::Core
    Qt6::DBus
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    PkgConfig::XCB
    PkgConfig::X11
)

dtk_add_config_meta_files(
    APPID "org.deepin.dde.shell"
    FILES configs/org.deepin.ds.topbar.json
)

ds_install_package(PACKAGE org.deepin.ds.topbar TARGET dde-topbar)

include(CTest)
if(BUILD_TESTING)
    add_executable(test-lunarcalendar
        tests/test_lunarcalendar.cpp
        src/lunarcalendar.cpp
        src/lunarcalendar.h
    )
    target_include_directories(test-lunarcalendar PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(test-lunarcalendar PRIVATE Qt6::Core)
    add_test(NAME lunarcalendar COMMAND test-lunarcalendar)

    add_executable(test-x11screenmetrics
        tests/test_x11screenmetrics.cpp
        src/x11screenmetrics.cpp
        src/x11screenmetrics.h
    )
    target_include_directories(test-x11screenmetrics PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    target_link_libraries(test-x11screenmetrics PRIVATE
        Qt6::Gui
        PkgConfig::X11
    )
    add_test(NAME x11screenmetrics COMMAND test-x11screenmetrics)
endif()
