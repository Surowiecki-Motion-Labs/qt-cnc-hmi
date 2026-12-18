cmake_minimum_required(VERSION 3.16)

project(HMI VERSION 1.4.0 LANGUAGES CXX)

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/hmiversion.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/hmiversion.h
    @ONLY)

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets SerialPort Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets SerialPort Network)

include(CTest)

set(PROJECT_SOURCES
        main.cpp
        cncprotocol.cpp
        uistate.cpp
        uistate.h
        cncprotocol.h
        cmdscheduler.cpp
        cmdscheduler.h
        programstreamer.cpp
        programstreamer.h
        connectionmonitor.cpp
        connectionmonitor.h
        settingsmigration.cpp
        settingsmigration.h
        hmitransport.cpp
        hmitransport.h
        mainwindow.cpp
        mainwindow_feed.cpp
        mainwindow.h
        mainwindow_jog.cpp
        mainwindow_program.cpp
        mainwindow_serial.cpp
        mainwindow_settings.cpp
        mainwindow_spindle.cpp
        mainwindow_status.cpp
        mainwindow.ui
)

if(${QT_VERSION_MAJOR} GREATER_EQUAL 6)
    qt_add_executable(HMI
        MANUAL_FINALIZATION
        ${PROJECT_SOURCES}
    )
else()
    if(ANDROID)
        add_library(HMI SHARED
            ${PROJECT_SOURCES}
        )
    else()
        add_executable(HMI
            ${PROJECT_SOURCES}
        )
    endif()
endif()

target_link_libraries(HMI PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::SerialPort
    Qt${QT_VERSION_MAJOR}::Network
)

target_include_directories(HMI PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(HMI PRIVATE -Wall -Wextra)
endif()

if(${QT_VERSION} VERSION_LESS 6.1.0)
  set(BUNDLE_ID_OPTION MACOSX_BUNDLE_GUI_IDENTIFIER com.example.HMI)
endif()
set_target_properties(HMI PROPERTIES
    ${BUNDLE_ID_OPTION}
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE TRUE
)

include(GNUInstallDirs)
install(TARGETS HMI
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(BUILD_TESTING)
    find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Test)
    add_subdirectory(tests)
endif()

if(QT_VERSION_MAJOR EQUAL 6)
    qt_finalize_executable(HMI)
endif()
