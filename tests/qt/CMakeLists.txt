# Copyright (c) 2026 TAMBO ai and others
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# https://www.eclipse.org/legal/epl-2.0/
#
# SPDX-License-Identifier: EPL-2.0

# Les essais de l'adaptateur Qt, quand Qt est là : -DCMAKE_PREFIX_PATH=<Qt>/6.9.0/mingw_64
find_package(Qt6 QUIET COMPONENTS Quick Test)
if(NOT Qt6Quick_FOUND OR NOT Qt6Test_FOUND)
    message(STATUS "TModeler : Qt absent, les essais de l'adaptateur Qt ne sont pas construits")
    return()
endif()

set(TM_UNIT ${PROJECT_SOURCE_DIR}/tests/unit)
add_executable(tm_tests_qt AdapterTest.cpp ${TM_UNIT}/samples/Models.cpp ${TM_UNIT}/support/TestApp.cpp)
set_target_properties(tm_tests_qt PROPERTIES AUTOMOC ON)
target_include_directories(tm_tests_qt PRIVATE ${TM_UNIT} $<TARGET_PROPERTY:TModeler,INCLUDE_DIRECTORIES>)
target_link_libraries(tm_tests_qt PRIVATE TModeler TModelerQtAdapter Qt6::Quick Qt6::Test GTest::gtest)
add_test(NAME tm_tests_qt COMMAND tm_tests_qt)
set_tests_properties(tm_tests_qt PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")
