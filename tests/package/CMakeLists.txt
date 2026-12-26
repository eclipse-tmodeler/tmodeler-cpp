# Copyright (c) 2026 TAMBO ai and others
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# https://www.eclipse.org/legal/epl-2.0/
#
# SPDX-License-Identifier: EPL-2.0

# Un programme qui trouve TModeler installé, et rien d'autre :
#   cmake --install <build> --prefix <dossier>
#   cmake -S tests/package -B <ailleurs> -DCMAKE_PREFIX_PATH=<dossier> && cmake --build <ailleurs> && ctest --test-dir <ailleurs>
cmake_minimum_required(VERSION 3.24)
project(TModelerPackageTest CXX)
find_package(TModeler 2.0 REQUIRED)
add_executable(tm_package main.cpp)
target_link_libraries(tm_package PRIVATE TModeler::TModeler)
get_target_property(TM_QT TModeler::TModelerQtAdapter INTERFACE_INCLUDE_DIRECTORIES)
if(NOT EXISTS "${TM_QT}/TVM.hpp")
    message(FATAL_ERROR "l'adaptateur Qt n'est pas installé : ${TM_QT}")
endif()
enable_testing()
add_test(NAME tm_package COMMAND tm_package)
