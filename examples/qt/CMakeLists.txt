# Copyright (c) 2026 TAMBO ai and others
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# https://www.eclipse.org/legal/epl-2.0/
#
# SPDX-License-Identifier: EPL-2.0

# Un petit programme Qt qui montre TModeler : créer, relire, chercher, fusionner deux modèles, une règle qui refuse, un TFlowX qui défile.
#   cmake -S examples/qt -B build-qt -G Ninja -DCMAKE_PREFIX_PATH=<Qt>/6.9.0/mingw_64 && cmake --build build-qt
cmake_minimum_required(VERSION 3.24)
project(TModelerQtExample VERSION 2.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick QuickControls2)
if(NOT TARGET TModeler::TModeler)
    add_subdirectory(../.. tmodeler)                            # dans ton projet : find_package(TModeler 2.0 REQUIRED), ou FetchContent
endif()

qt_add_executable(tm_example_qt WIN32 main.cpp models.h models.cpp viewmodels.hpp auto.cpp)
qt_add_resources(tm_example_qt screen PREFIX "/" FILES Main.qml)
target_link_libraries(tm_example_qt PRIVATE Qt6::Quick Qt6::QuickControls2 TModeler::TModeler TModeler::TModelerQtAdapter)

if(TMODELER_BUILD_TESTS)
    add_test(NAME tm_example_qt COMMAND tm_example_qt --auto)
endif()
