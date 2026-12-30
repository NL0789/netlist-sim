# SPDX-FileCopyrightText: 2023 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

set(INC
  ../include
  ../io
  ../../makesrna
)

set(INC_SYS
)

set(SRC
  spacetypes.cc
)

# This fork registers only the Netlist, File Browser, Text, and Top Bar spaces.
set(LIB
  PRIVATE bf::asset_system
  PRIVATE bf::blenkernel
  PRIVATE bf::blenlib
  PRIVATE bf::dna
  bf_editor_asset
  bf_editor_gizmo_library
  bf_editor_id_management
  bf_editor_interface
  bf_editor_screen
  bf_editor_space_file
  bf_editor_space_node
  bf_editor_space_text
  bf_editor_space_topbar
  bf_editor_transform
  bf_editor_undo
  bf_editor_util
  PRIVATE bf::gpu
  PRIVATE bf::intern::guardedalloc
  PRIVATE bf::nodes
  PRIVATE bf::windowmanager
)

blender_add_lib(bf_editor_space_api "${SRC}" "${INC}" "${INC_SYS}" "${LIB}")
