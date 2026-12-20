/* SPDX-FileCopyrightText: 2026 Netlist Tree Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#pragma once

#include "BKE_node.hh"

namespace blender {

extern bke::bNodeTreeType *ntreeType_Netlist;

void register_node_tree_type_netlist();

}  // namespace blender
