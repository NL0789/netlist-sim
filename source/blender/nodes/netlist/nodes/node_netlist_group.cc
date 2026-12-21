/* SPDX-FileCopyrightText: 2026 Netlist Tree Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include "BKE_node.hh"

#include "BLI_assert.h"

#include "BLT_translation.hh"

#include "NOD_common.hh"

#include "RNA_access.hh"

#include "node_common.h"
#include "node_util.hh"

namespace blender::nodes::node_netlist_group_cc {

static bool netlist_group_poll(const bke::bNodeType * /*ntype*/,
                               const bNodeTree *ntree,
                               const char **r_disabled_hint)
{
  if (ntree->type != NTREE_NETLIST) {
    *r_disabled_hint = RPT_("Only available in Netlist node trees");
    return false;
  }

  return true;
}

static void register_node_type_netlist_group()
{
  static bke::bNodeType ntype;

  bke::node_type_base_custom(
      ntype, "NetlistNodeGroup", "Group", "GROUP", NODE_CLASS_GROUP);

  ntype.enum_name_legacy = "GROUP";
  ntype.type_legacy = NODE_GROUP;

  ntype.poll = netlist_group_poll;
  ntype.poll_instance = node_group_poll_instance;
  ntype.insert_link = node_insert_link_default;

  ntype.ui_class = node_group_ui_class;
  ntype.ui_description_fn = node_group_ui_description;

  ntype.rna_ext.srna = RNA_struct_find("NetlistNodeGroup");
  BLI_assert(ntype.rna_ext.srna != nullptr);
  RNA_struct_blender_type_set(ntype.rna_ext.srna, &ntype);

  ntype.minwidth = bke::NodeWidth::GroupMin;
  ntype.labelfunc = node_group_label;
  ntype.declare = node_group_declare;

  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_group)

}  // namespace blender::nodes::node_netlist_group_cc
