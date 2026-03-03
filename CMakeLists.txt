cmake_minimum_required(VERSION 3.16)
project(FastSSH VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets)
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBSSH REQUIRED IMPORTED_TARGET libssh)

add_executable(FastSSH
    main.cpp
    MainWindow.cpp
    MainWindow.h
    SSHSession.cpp
    SSHSession.h
    TerminalWidget.cpp
    TerminalWidget.h
    VT100Emulator.cpp
    VT100Emulator.h
    ProfileManager.cpp
    ProfileManager.h
)

target_link_libraries(FastSSH PRIVATE
    Qt6::Core
    Qt6::Widgets
    PkgConfig::LIBSSH
)
