# SPDX-FileCopyrightText: 2026 Netlist Tree Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

set(INC
  .
  ..
  ../intern
  ../../editors/include
  ../../makesrna
  ${CMAKE_BINARY_DIR}/source/blender/makesrna
)

set(INC_SYS
)

set(SRC
  nodes/node_netlist_basic.cc
  nodes/node_netlist_boolean.cc
  nodes/node_netlist_bus.cc
  nodes/node_netlist_memory.cc
  nodes/node_netlist_group.cc

  node_netlist_socket.cc
  node_netlist_socket.hh
  node_netlist_util.cc
  node_netlist_util.hh
)

set(LIB
  PRIVATE bf::blenkernel
  PRIVATE bf::blenlib
  PRIVATE bf::blentranslation
  PRIVATE bf::dna
  PRIVATE bf::intern::guardedalloc
  PRIVATE bf::blenloader
  PRIVATE bf::windowmanager
)

add_node_discovery(
  bf_nodes_netlist_generated
  "${SRC}"
  ${CMAKE_CURRENT_BINARY_DIR}/register_netlist_nodes.cc
  register_netlist_nodes
)

list(APPEND LIB
  bf_nodes_netlist_generated
)

blender_add_lib(bf_nodes_netlist "${SRC}" "${INC}" "${INC_SYS}" "${LIB}")

target_link_libraries(bf_nodes_netlist_generated bf_nodes_netlist)

blender_set_target_unity_build(bf_nodes_netlist 10)
