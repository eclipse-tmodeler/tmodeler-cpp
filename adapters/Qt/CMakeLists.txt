# Copyright (c) 2026 TAMBO ai and others
#
# This program and the accompanying materials are made available under the
# terms of the Eclipse Public License 2.0 which is available at
# https://www.eclipse.org/legal/epl-2.0/
#
# SPDX-License-Identifier: EPL-2.0

# Des en-têtes seulement : c'est le programme qui apporte son Qt.
add_library(TModelerQtAdapter INTERFACE)
add_library(TModeler::TModelerQtAdapter ALIAS TModelerQtAdapter)
target_include_directories(TModelerQtAdapter INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/tmodeler/adapters/Qt>)
target_link_libraries(TModelerQtAdapter INTERFACE TModeler)

if(TMODELER_INSTALL)
    install(TARGETS TModelerQtAdapter EXPORT TModelerTargets)
    install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/tmodeler/adapters/Qt FILES_MATCHING PATTERN "*.hpp")
endif()
