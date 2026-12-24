/* SPDX-FileCopyrightText: 2026 Netlist Tree Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include "MEM_guardedalloc.h"

#include "DNA_node_types.h"

#include "BKE_node.hh"

#include "node_common.h"

#include "BLT_translation.hh"

#include "RNA_prototypes.hh"

#include "UI_resources.hh"

namespace blender {

bke::bNodeTreeType *ntreeType_Netlist = nullptr;

static bool netlist_node_tree_socket_type_valid(
    bke::bNodeTreeType * /*treetype*/,
    bke::bNodeSocketType *socket_type)
{
  return socket_type->idname == "NodeSocketNetlistSignal"_ustr ||
         socket_type->idname == "NodeSocketNetlistState"_ustr;
}

static void netlist_node_tree_update(bNodeTree *ntree)
{
  bke::node_tree_set_output(*ntree);
  ntree_update_reroute_nodes(ntree);
}

void register_node_tree_type_netlist()
{
  bke::bNodeTreeType *tt = ntreeType_Netlist =
      MEM_new<bke::bNodeTreeType>(__func__);

  tt->type = NTREE_NETLIST;
  tt->idname = "NetlistNodeTree"_ustr;
  tt->group_idname = "NetlistNodeGroup"_ustr;
  tt->ui_name = N_("Netlist Node Editor");
  tt->ui_icon = ICON_NODETREE;
  tt->ui_description = N_("Create and edit digital logic netlists");

  tt->rna_ext.srna = RNA_NetlistNodeTree;
  tt->valid_socket_type = netlist_node_tree_socket_type_valid;
  tt->update = netlist_node_tree_update;

  bke::node_tree_type_add(*tt);
}

}  // namespace blender
