# SPDX-FileCopyrightText: 2023 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

set(INC
  ../include
  ../../ikplugin
  ../../makesrna
  # RNA_prototypes.hh
  ${CMAKE_BINARY_DIR}/source/blender/makesrna
)
set(INC_SYS
)

set(SRC
  transform.cc
  transform_constraints.cc
  transform_convert.cc
  transform_convert_node.cc
  transform_draw_cursors.cc
  transform_generics.cc
  transform_gizmo_2d.cc
  transform_gizmo_3d.cc
  transform_gizmo_3d_cage.cc
  transform_gizmo_3d_shear.cc
  transform_gizmo_extrude_3d.cc
  transform_input.cc
  transform_mode.cc
  transform_mode_translate.cc
  transform_ops.cc
  transform_orientations.cc
  transform_snap.cc
  transform_snap_animation.cc
  transform_snap_object.cc
  transform_snap_object_armature.cc
  transform_snap_object_camera.cc
  transform_snap_object_curve.cc
  transform_snap_object_editmesh.cc
  transform_snap_object_lattice.cc
  transform_snap_object_mesh.cc

  transform.hh
  transform_constraints.hh
  transform_convert.hh
  transform_draw_cursors.hh
  transform_gizmo.hh
  transform_mode.hh
  transform_orientations.hh
  transform_snap.hh
  transform_snap_object.hh
)

set(LIB
  PRIVATE bf::animrig
  PRIVATE bf::blenfont
  PRIVATE bf::blentranslation
  PRIVATE bf::blenkernel
  PRIVATE bf::blenlib
  PRIVATE bf::bmesh
  PRIVATE bf::depsgraph
  PRIVATE bf::dna
  bf_editor_mask
  PRIVATE bf::gpu
  PRIVATE bf::imbuf
  PRIVATE bf::intern::guardedalloc
  PRIVATE bf::nodes
  PRIVATE bf::render
  PRIVATE bf::windowmanager
)

blender_add_lib(bf_editor_transform "${SRC}" "${INC}" "${INC_SYS}" "${LIB}")

# RNA_prototypes.hh
add_dependencies(bf_editor_transform bf_rna)
