cmake_minimum_required(VERSION 3.16)

project(GameGraphicsItem VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

option(BUILD_SHARED_LIBS "Build GameGraphicsItem as a shared library" ON)
option(GAMEGRAPHICSITEM_BUILD_TESTS "Build unit tests" ON)
option(GAMEGRAPHICSITEM_BUILD_EXAMPLES "Build example applications (including Super Mario demo)" ON)

include(GNUInstallDirs)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Gui Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Gui Widgets)

set(GAMEGRAPHICSITEM_HEADERS
    collider.h
    gamecomponent.h
    gamegraphicsitem.h
    gamegraphicsitem_global.h
    gamepath.h
    gamescene.h
    gameview.h
    log.h
    mathcustom.h
    objectpool.h
    qgraphicsbackgroundscene.h
    resourcemanager.h
    timetool.h
)

set(GAMEGRAPHICSITEM_SOURCES
    collider.cpp
    gamegraphicsitem.cpp
    gamepath.cpp
    gamescene.cpp
    gameview.cpp
    log.cpp
    math.cpp
    qgraphicsbackgroundscene.cpp
    resourcemanager.cpp
    timetool.cpp
)

add_library(GameGraphicsItem
    ${GAMEGRAPHICSITEM_HEADERS}
    ${GAMEGRAPHICSITEM_SOURCES}
)

add_library(GameGraphicsItem::GameGraphicsItem ALIAS GameGraphicsItem)

target_compile_definitions(GameGraphicsItem
    PRIVATE
        GAMEGRAPHICSITEM_LIBRARY
        QT_DEPRECATED_WARNINGS
)

if(NOT BUILD_SHARED_LIBS)
    target_compile_definitions(GameGraphicsItem PUBLIC GAMEGRAPHICSITEM_STATIC)
endif()

target_include_directories(GameGraphicsItem
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/GameGraphicsItem>
)

target_link_libraries(GameGraphicsItem
    PUBLIC
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Gui
        Qt${QT_VERSION_MAJOR}::Widgets
)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(GameGraphicsItem PRIVATE -Wall -Wextra)
endif()

install(TARGETS GameGraphicsItem
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES ${GAMEGRAPHICSITEM_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/GameGraphicsItem
)

if(GAMEGRAPHICSITEM_BUILD_EXAMPLES)
    add_subdirectory(examples/super_mario_demo)
endif()

if(GAMEGRAPHICSITEM_BUILD_TESTS)
    enable_testing()
    find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS Test)
    if(Qt${QT_VERSION_MAJOR}Test_FOUND)
        add_subdirectory(tests)
    else()
        message(STATUS "Qt${QT_VERSION_MAJOR}Test not found; skipping unit tests.")
    endif()
endif()
