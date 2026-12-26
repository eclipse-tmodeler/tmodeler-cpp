# Copyright (c) 2026 TAMBO ai and others
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# https://www.eclipse.org/legal/epl-2.0/
#
# SPDX-License-Identifier: EPL-2.0

cmake_minimum_required(VERSION 3.24)
project(TModeler VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)

include(GNUInstallDirs)
include(FetchContent)

# Projet principal, ou récupéré par un autre (FetchContent, add_subdirectory, vcpkg, Conan).
option(TMODELER_BUILD_TESTS "Construire les tests de TModeler" ${PROJECT_IS_TOP_LEVEL})
option(TMODELER_BUILD_EXAMPLES "Construire le programme d'essai (Qt)" OFF)
option(TMODELER_INSTALL "Règles d'installation de TModeler" ${PROJECT_IS_TOP_LEVEL})
option(TMODELER_SYSTEM_SQLITE "Prendre SQLite chez vcpkg, Conan ou le système, au lieu de celui du dépôt" OFF)
option(TMODELER_PCH "En-têtes précompilés : pour développer TModeler lui-même" OFF)

# ---------------------------------------------------------------- nlohmann/json : celui qui est installé, téléchargé sinon
if(NOT TARGET nlohmann_json::nlohmann_json)
    if(TMODELER_INSTALL)
        set(JSON_Install ON CACHE BOOL "TModeler installé l'emmène avec lui")
    endif()
    FetchContent_Declare(nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.11.2
        FIND_PACKAGE_ARGS 3.11 CONFIG)
    FetchContent_MakeAvailable(nlohmann_json)
endif()

# ---------------------------------------------------------------- la bibliothèque
file(GLOB_RECURSE TM_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp)
file(GLOB_RECURSE TM_HEADERS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/include/*.h ${CMAKE_CURRENT_SOURCE_DIR}/include/*.hpp ${CMAKE_CURRENT_SOURCE_DIR}/src/*.h)

if(WIN32)
    set(TM_KIND STATIC)                                         # une DLL aurait ses propres modèles, à côté de ceux du programme
endif()
add_library(TModeler ${TM_KIND} ${TM_SOURCES} ${TM_HEADERS})
add_library(TModeler::TModeler ALIAS TModeler)

target_include_directories(TModeler
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/tmodeler>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src)
find_package(Threads REQUIRED)
target_link_libraries(TModeler PUBLIC nlohmann_json::nlohmann_json Threads::Threads)
target_compile_features(TModeler PUBLIC cxx_std_17)
set_target_properties(TModeler PROPERTIES POSITION_INDEPENDENT_CODE ON VERSION ${PROJECT_VERSION} SOVERSION ${PROJECT_VERSION_MAJOR})

# SQLite, avec le chargement d'extensions (SpatiaLite) : celui du dépôt, ou celui d'un gestionnaire de paquets.
if(TMODELER_SYSTEM_SQLITE)
    find_package(SQLite3 3.24 REQUIRED)
    target_link_libraries(TModeler PRIVATE SQLite::SQLite3)
else()
    target_sources(TModeler PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/sqlite/sqlite3.c)
    target_include_directories(TModeler PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/sqlite)
    target_compile_definitions(TModeler PRIVATE
        SQLITE_THREADSAFE=1
        SQLITE_ENABLE_FTS5
        SQLITE_ENABLE_COLUMN_METADATA
        SQLITE_ENABLE_RTREE)
    target_link_libraries(TModeler PRIVATE ${CMAKE_DL_LIBS})
endif()
if(MSVC)
    # Les sources sont en UTF-8, et les textes du programme aussi.
    target_compile_options(TModeler PUBLIC $<$<COMPILE_LANGUAGE:CXX>:/utf-8 /bigobj /Zc:__cplusplus>)
endif()
if(TMODELER_PCH)
    target_precompile_headers(TModeler PRIVATE $<$<COMPILE_LANGUAGE:CXX>:<nlohmann/json.hpp>> $<$<COMPILE_LANGUAGE:CXX>:<functional>> $<$<COMPILE_LANGUAGE:CXX>:<map>>)
    set_source_files_properties(${CMAKE_CURRENT_SOURCE_DIR}/dependencies/sqlite/sqlite3.c PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endif()

source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/src PREFIX "Source Files" FILES ${TM_SOURCES})

# ---------------------------------------------------------------- l'installer : find_package(TModeler)
if(TMODELER_INSTALL)
    include(CMakePackageConfigHelpers)
    set(TM_PACKAGE ${CMAKE_INSTALL_LIBDIR}/cmake/TModeler)
    # Ses dossiers s'appellent `core`, `model`, `field`… : ils sont dans `include/tmodeler`, pour ne gêner aucune autre bibliothèque.
    install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tmodeler)
    install(TARGETS TModeler EXPORT TModelerTargets
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
    install(EXPORT TModelerTargets NAMESPACE TModeler:: DESTINATION ${TM_PACKAGE})
    configure_package_config_file(cmake/TModelerConfig.cmake.in ${CMAKE_CURRENT_BINARY_DIR}/TModelerConfig.cmake INSTALL_DESTINATION ${TM_PACKAGE})
    write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/TModelerConfigVersion.cmake COMPATIBILITY SameMajorVersion)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/TModelerConfig.cmake ${CMAKE_CURRENT_BINARY_DIR}/TModelerConfigVersion.cmake DESTINATION ${TM_PACKAGE})
endif()

# ---------------------------------------------------------------- Qt : cible TModelerQtAdapter, sans dépendance à Qt
add_subdirectory(adapters/Qt)

# ---------------------------------------------------------------- les tests
if(TMODELER_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/unit)
    add_subdirectory(tests/qt)
endif()

if(TMODELER_BUILD_EXAMPLES)
    add_subdirectory(examples/qt)
endif()
