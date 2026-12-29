/* SPDX-FileCopyrightText: 2023 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include "NOD_register.hh"
#include "NOD_socket.hh"
#include "NOD_netlist.hh"

#include "netlist/node_netlist_socket.hh"

#include "BKE_node.hh"
#include "BKE_node_legacy_types.hh"

#include "BLT_translation.hh"

#include "UI_resources.hh"

namespace blender {

static bool node_undefined_poll(const bke::bNodeType * /*ntype*/,
                                const bNodeTree * /*nodetree*/,
                                const char ** /*r_disabled_hint*/)
{
  /* this type can not be added deliberately, it's just a placeholder */
  return false;
}

/* register fallback types used for undefined tree, nodes, sockets */
static void register_undefined_types()
{
  /* NOTE: these types are not registered in the type hashes,
   * they are just used as placeholders in case the actual types are not registered.
   */

  bke::NodeTreeTypeUndefined.type = NTREE_UNDEFINED;
  bke::NodeTreeTypeUndefined.idname = "NodeTreeUndefined"_ustr;
  bke::NodeTreeTypeUndefined.ui_name = N_("Undefined");
  bke::NodeTreeTypeUndefined.ui_description = N_("Undefined Node Tree Type");

  bke::node_type_base_custom(bke::NodeTypeUndefined, "NodeUndefined", "Undefined", "UNDEFINED", 0);
  bke::NodeTypeUndefined.poll = node_undefined_poll;

  bke::NodeSocketTypeUndefined.idname = "NodeSocketUndefined"_ustr;
  /* extra type info for standard socket types */
  bke::NodeSocketTypeUndefined.type = SOCK_CUSTOM;
  bke::NodeSocketTypeUndefined.subtype = PROP_NONE;

  bke::NodeSocketTypeUndefined.use_link_limits_of_type = true;
  bke::NodeSocketTypeUndefined.input_link_limit = 0xFFF;
  bke::NodeSocketTypeUndefined.output_link_limit = 0xFFF;
}

void register_nodes()
{
  register_undefined_types();

  register_standard_node_socket_types();
  register_netlist_socket_types();

  register_node_tree_type_netlist();

  register_node_type_frame();
  register_node_type_reroute();
  register_node_type_implicit_conversion();
  register_node_type_group_input();
  register_node_type_group_output();

  register_netlist_nodes();
}

}  // namespace blender
