/* SPDX-FileCopyrightText: 2026 Netlist Tree Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include "BKE_node.hh"

#include "NOD_register.hh"
#include "NOD_socket_declarations.hh"

#include "BLT_translation.hh"

#include "UI_interface_layout.hh"
#include "UI_resources.hh"

#include "node_netlist_util.hh"

namespace blender::nodes::node_netlist_bus_cc {

static bool netlist_node_poll(const bke::bNodeType * /*ntype*/,
                              const bNodeTree *ntree,
                              const char **r_disabled_hint)
{
  if (ntree->type != NTREE_NETLIST) {
    *r_disabled_hint = RPT_("Only available in Netlist node trees");
    return false;
  }
  return true;
}

/* -------------------------------------------------------------------- */
/* CONCAT                                                               */
/* -------------------------------------------------------------------- */

static void node_declare_concat(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("A"_ustr).idname("NodeSocketNetlistSignal");
  b.add_input<decl::Custom>("B"_ustr).idname("NodeSocketNetlistSignal");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void register_node_type_netlist_concat()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeConcat"_ustr);
  ntype.ui_name = "CONCAT";
  ntype.ui_description = "Concatenate two buses";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_concat;
  ntype.poll = netlist_node_poll;

  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_concat)

/* -------------------------------------------------------------------- */
/* SELECT                                                               */
/* -------------------------------------------------------------------- */

static void node_declare_select(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("A"_ustr).idname("NodeSocketNetlistSignal");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void node_layout_select(ui::Layout &layout, bContext * /*C*/, PointerRNA *ptr)
{
  layout.use_property_split_set(true);
  layout.use_property_decorate_set(false);
  layout.prop(ptr, "index", UI_ITEM_NONE, "Index", ICON_NONE);
}

static void register_node_type_netlist_select()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeSelect"_ustr);
  ntype.ui_name = "SELECT";
  ntype.ui_description = "Select one bit from a bus";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_select;
  ntype.poll = netlist_node_poll;
  ntype.draw_buttons = node_layout_select;

  node_netlist_type_storage(ntype);
  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_select)

/* -------------------------------------------------------------------- */
/* SLICE                                                                */
/* -------------------------------------------------------------------- */

static void node_declare_slice(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("A"_ustr).idname("NodeSocketNetlistSignal");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void node_layout_slice(ui::Layout &layout, bContext * /*C*/, PointerRNA *ptr)
{
  layout.use_property_split_set(true);
  layout.use_property_decorate_set(false);
  layout.prop(ptr, "slice_start", UI_ITEM_NONE, "Start", ICON_NONE);
  layout.prop(ptr, "slice_end", UI_ITEM_NONE, "End", ICON_NONE);
}

static void register_node_type_netlist_slice()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeSlice"_ustr);
  ntype.ui_name = "SLICE";
  ntype.ui_description = "Extract an inclusive range of bits from a bus";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_slice;
  ntype.poll = netlist_node_poll;
  ntype.draw_buttons = node_layout_slice;

  node_netlist_type_storage(ntype);
  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_slice)

}  // namespace blender::nodes::node_netlist_bus_cc
