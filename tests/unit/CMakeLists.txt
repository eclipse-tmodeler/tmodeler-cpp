# Copyright (c) 2026 TAMBO ai and others
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# https://www.eclipse.org/legal/epl-2.0/
#
# SPDX-License-Identifier: EPL-2.0

if(NOT TARGET GTest::gtest)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0
        FIND_PACKAGE_ARGS NAMES GTest CONFIG)
    FetchContent_MakeAvailable(googletest)
endif()

file(GLOB_RECURSE TM_TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/*.cpp)
if(TM_TESTS)
    add_executable(tm_tests ${TM_TESTS})
    target_include_directories(tm_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(tm_tests PRIVATE TModeler GTest::gtest GTest::gtest_main)
    # Le cahier d'essais commun avec Kotlin : à la racine du dépôt des deux versions, ou à côté de celle-ci.
    find_file(TMODELER_CAS cas.json PATHS ${PROJECT_SOURCE_DIR}/tests-communs ${PROJECT_SOURCE_DIR}/../../tests-communs NO_DEFAULT_PATH REQUIRED)
    target_compile_definitions(tm_tests PRIVATE TMODELER_CAS="${TMODELER_CAS}")
    target_include_directories(tm_tests PRIVATE $<TARGET_PROPERTY:TModeler,INCLUDE_DIRECTORIES>)       # `sqlite3.h`, le même que le sien
    if(TMODELER_PCH)
        target_precompile_headers(tm_tests PRIVATE <nlohmann/json.hpp> <gtest/gtest.h>)
    endif()
    add_test(NAME tm_tests COMMAND tm_tests)
endif()
