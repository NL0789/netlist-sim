# SPDX-FileCopyrightText: 2026 Netlist Tree Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Reduced interactive Blender build for the Netlist workflow.
#
# Usage:
#   make netlist ninja
#
# This starts from Blender's lite profile, then keeps the desktop windowing
# backends available on Linux and enables the Netlist-specific editor set.

include("${CMAKE_CURRENT_LIST_DIR}/blender_lite.cmake")

set(WITH_NETLIST_MINIMAL       ON  CACHE BOOL "" FORCE)
set(WITH_BLENDER               ON  CACHE BOOL "" FORCE)
set(WITH_PYTHON                ON  CACHE BOOL "" FORCE)
set(WITH_PYTHON_SECURITY       ON  CACHE BOOL "" FORCE)
set(WITH_BLENDER_THUMBNAILER   OFF CACHE BOOL "" FORCE)

# Python scripts and Node Wrangler do not require NumPy or optional pip packages.
set(WITH_PYTHON_NUMPY          OFF CACHE BOOL "" FORCE)
set(WITH_PYTHON_INSTALL_NUMPY  OFF CACHE BOOL "" FORCE)
set(WITH_PYTHON_INSTALL_REQUESTS OFF CACHE BOOL "" FORCE)
set(WITH_PYTHON_INSTALL_ZSTANDARD OFF CACHE BOOL "" FORCE)

# Keep the standard OpenGL UI path; Vulkan and Metal are not needed for this
# editor-focused build.
set(WITH_OPENGL_BACKEND        ON  CACHE BOOL "" FORCE)
set(WITH_VULKAN_BACKEND        OFF CACHE BOOL "" FORCE)
set(WITH_METAL_BACKEND         OFF CACHE BOOL "" FORCE)

set(WITH_CPU_CHECK             OFF CACHE BOOL "" FORCE)
set(WITH_RENDERDOC             OFF CACHE BOOL "" FORCE)
set(WITH_GTESTS                OFF CACHE BOOL "" FORCE)
set(WITH_DOC_MANPAGE           OFF CACHE BOOL "" FORCE)

# Do not force a single Linux display server: preserve both desktop backends.
if(UNIX AND NOT APPLE)
  set(WITH_GHOST_X11            ON CACHE BOOL "" FORCE)
  set(WITH_GHOST_WAYLAND        ON CACHE BOOL "" FORCE)
endif()
