# plugins/CumulativeStats/CMakeLists.txt
#
# SPDX-License-Identifier: AGPL-3.0-or-later

cmake_minimum_required(VERSION 3.18)
project(CumulativeStatsPlugin LANGUAGES CXX)

# --- Qt ----------------------------------------------------------------------
# Same order as retroshare-gui: Qt6 first, then Qt5. The plugin needs the Qt
# version RetroShare was built with, -DCMAKE_DISABLE_FIND_PACKAGE_Qt6=ON forces Qt5.
if(NOT DEFINED QT_VERSION_MAJOR)
    find_package(Qt6 QUIET COMPONENTS Core)
    if(Qt6_FOUND)
        set(QT_VERSION_MAJOR 6)
    else()
        set(QT_VERSION_MAJOR 5)
    endif()
endif()
find_package(Qt${QT_VERSION_MAJOR} COMPONENTS Core Widgets Network Xml Charts REQUIRED)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# --- Sources -----------------------------------------------------------------
add_library(CumulativeStats MODULE
    CumulativeStatsPlugin.cpp
    CumulativeStatsStore.cpp
    CumulativeStatsWidget.cpp
    TurtleStatsViews.cpp
    TurtleStatsWidget.cpp
    GlobalRouterStatsViews.cpp
    GlobalRouterStatsWidget.cpp
    StatsUtils.cpp

    CumulativeStatsPlugin.h
    CumulativeStatsStore.h
    CumulativeStatsWidget.h
    TurtleStatsViews.h
    TurtleStatsWidget.h
    GlobalRouterStatsViews.h
    GlobalRouterStatsWidget.h
    StatsUtils.h

    TurtleStatsWidget.ui
    GlobalRouterStatsWidget.ui

    CumulativeStats_images.qrc
)

set_target_properties(CumulativeStats PROPERTIES
    PREFIX "lib"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins"
)

# --- Own version (numbers in cumulativestats_version.h.in) -------------------
set(CUMULATIVESTATS_GIT_REV 0000000)
find_package(Git QUIET)
if(GIT_FOUND AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git/HEAD")
    execute_process(COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                    OUTPUT_VARIABLE CUMULATIVESTATS_GIT_HEAD
                    OUTPUT_STRIP_TRAILING_WHITESPACE
                    ERROR_QUIET)
    # Seven digits exactly: the number has to fit an int
    if(CUMULATIVESTATS_GIT_HEAD MATCHES "^[0-9a-f]+$")
        string(SUBSTRING "${CUMULATIVESTATS_GIT_HEAD}" 0 7 CUMULATIVESTATS_GIT_REV)
    endif()
    # re-run CMake after a commit, pull or checkout
    foreach(git_file HEAD logs/HEAD)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git/${git_file}")
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
                         "${CMAKE_CURRENT_SOURCE_DIR}/.git/${git_file}")
        endif()
    endforeach()
endif()

# The template uses qmake's $$CUMULATIVESTATS_GIT_REV syntax
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_CURRENT_SOURCE_DIR}/cumulativestats_version.h.in")
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/cumulativestats_version.h.in" VERSION_H)
string(REPLACE "$$CUMULATIVESTATS_GIT_REV" "${CUMULATIVESTATS_GIT_REV}" VERSION_H "${VERSION_H}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/cumulativestats_version.h.tmp" "${VERSION_H}")
configure_file("${CMAKE_CURRENT_BINARY_DIR}/cumulativestats_version.h.tmp"
               "${CMAKE_CURRENT_BINARY_DIR}/cumulativestats_version.h" COPYONLY)
# A qmake build in the source directory leaves its own copy there. The compiler
# finds that one first, so keep it up to date.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cumulativestats_version.h")
    configure_file("${CMAKE_CURRENT_BINARY_DIR}/cumulativestats_version.h.tmp"
                   "${CMAKE_CURRENT_SOURCE_DIR}/cumulativestats_version.h" COPYONLY)
endif()

# --- RetroShare --------------------------------------------------------------
# Works inside the RetroShare build (add_subdirectory) and standalone, as long as
# the plugin lives in <RetroShare>/plugins/CumulativeStats.
get_filename_component(RS_SUPERPROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

target_include_directories(CumulativeStats PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_BINARY_DIR}   # generated cumulativestats_version.h
    ${RS_SUPERPROJECT_ROOT}/libretroshare/src
    ${RS_SUPERPROJECT_ROOT}/retroshare-gui/src
    ${RS_SUPERPROJECT_ROOT}/supportlibs/rapidjson/include
)

if(WIN32)
    target_compile_definitions(CumulativeStats PRIVATE WINDOWS_SYS)

    # A Windows DLL has to resolve every symbol at link time. On Linux the symbols
    # come from the running RetroShare.
    if(TARGET retroshare AND TARGET retroshare-gui)
        target_link_libraries(CumulativeStats PRIVATE retroshare retroshare-gui)
    else()
        # Standalone: use the import libraries of a RetroShare CMake build
        set(RS_BUILD_DIR "${RS_SUPERPROJECT_ROOT}/Build-cmake" CACHE PATH
            "RetroShare build directory to link against when building standalone")

        find_library(RS_LIBRETROSHARE_IMPLIB NAMES retroshare
                     HINTS "${RS_BUILD_DIR}/libretroshare" NO_DEFAULT_PATH)
        find_library(RS_GUI_IMPLIB NAMES retroshare-gui
                     HINTS "${RS_BUILD_DIR}/retroshare-gui" NO_DEFAULT_PATH)

        if(NOT RS_LIBRETROSHARE_IMPLIB OR NOT RS_GUI_IMPLIB)
            message(FATAL_ERROR
                "Standalone Windows build needs the import libraries of a built "
                "RetroShare. Looked in ${RS_BUILD_DIR} for libretroshare.dll.a and "
                "libretroshare-gui.dll.a. Build RetroShare with CMake first, or set "
                "-DRS_BUILD_DIR=<its build directory>.")
        endif()
        target_link_libraries(CumulativeStats PRIVATE
            "${RS_LIBRETROSHARE_IMPLIB}" "${RS_GUI_IMPLIB}")
    endif()
endif()

target_link_libraries(CumulativeStats PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Network
    Qt${QT_VERSION_MAJOR}::Xml
    Qt${QT_VERSION_MAJOR}::Charts
)

# --- Compiler ----------------------------------------------------------------
target_compile_features(CumulativeStats PRIVATE cxx_std_17)
target_compile_definitions(CumulativeStats PRIVATE RS_NO_WARN_DEPRECATED)
target_compile_options(CumulativeStats PRIVATE
    $<$<CXX_COMPILER_ID:GNU>:-Wall;-Wextra;-Wno-deprecated-declarations>
    $<$<AND:$<CXX_COMPILER_ID:GNU>,$<VERSION_GREATER_EQUAL:$<CXX_COMPILER_VERSION>,15>>:-Wno-template-body>
)
if(RS_DEVELOPMENT_BUILD)
    target_compile_options(CumulativeStats PRIVATE
        $<$<CXX_COMPILER_ID:GNU>:-g;-O0>
    )
endif()

install(TARGETS CumulativeStats DESTINATION lib/retroshare/plugins)
