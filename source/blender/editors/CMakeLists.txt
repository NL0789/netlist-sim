# SPDX-FileCopyrightText: 2023 Blender Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

if(WITH_BLENDER)
  # This fork has only one supported editor set: Netlist and Python Text.
  add_definitions(-DWITH_NETLIST_MINIMAL)

  add_subdirectory(asset)
  add_subdirectory(gizmo_library)
  add_subdirectory(id_management)
  add_subdirectory(interface)
  add_subdirectory(mask) # Required by the generic transform editor library.
  add_subdirectory(space_api)
  add_subdirectory(space_file)
  add_subdirectory(space_node)
  add_subdirectory(space_text)
  add_subdirectory(space_topbar)
  add_subdirectory(screen)
  add_subdirectory(transform)
  add_subdirectory(undo)
  add_subdirectory(util)
endif()

add_subdirectory(datafiles)
