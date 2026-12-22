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

namespace blender::nodes::node_netlist_basic_cc {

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
/* Input                                                                */
/* -------------------------------------------------------------------- */

static void node_declare_input(NodeDeclarationBuilder &b)
{
  b.add_output<decl::Custom>("Signal"_ustr)
      .idname("NodeSocketNetlistSignal");
}

static void node_layout_input(ui::Layout &layout, bContext * /*C*/, PointerRNA *ptr)
{
  layout.use_property_split_set(true);
  layout.use_property_decorate_set(false);
  layout.prop(ptr, "signal_name", UI_ITEM_NONE, "Signal Name", ICON_NONE);
  layout.prop(ptr, "signal_width", UI_ITEM_NONE, "Signal Width", ICON_NONE);
}

static void register_node_type_netlist_input()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeInput"_ustr);

  ntype.ui_name = "Input";
  ntype.ui_description = "Expose an external input signal to the netlist";
  ntype.nclass = NODE_CLASS_INPUT;
  ntype.declare = node_declare_input;
  ntype.poll = netlist_node_poll;
  ntype.draw_buttons = node_layout_input;

  node_netlist_type_storage(ntype);
  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_input)

/* -------------------------------------------------------------------- */
/* Output                                                               */
/* -------------------------------------------------------------------- */

static void node_declare_output(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("Signal"_ustr)
      .idname("NodeSocketNetlistSignal");
}

static void node_layout_output(ui::Layout &layout, bContext * /*C*/, PointerRNA *ptr)
{
  layout.use_property_split_set(true);
  layout.use_property_decorate_set(false);
  layout.prop(ptr, "signal_name", UI_ITEM_NONE, "Signal Name", ICON_NONE);
}

static void register_node_type_netlist_output()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeOutput"_ustr);

  ntype.ui_name = "Output";
  ntype.ui_description = "Expose a netlist signal as an external output";
  ntype.nclass = NODE_CLASS_OUTPUT;
  ntype.declare = node_declare_output;
  ntype.poll = netlist_node_poll;
  ntype.draw_buttons = node_layout_output;

  node_netlist_type_storage(ntype);
  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_output)

/* -------------------------------------------------------------------- */
/* Constant                                                             */
/* -------------------------------------------------------------------- */

static void node_declare_constant(NodeDeclarationBuilder &b)
{
  b.add_output<decl::Custom>("Value"_ustr)
      .idname("NodeSocketNetlistSignal");
}

static void node_layout_constant(ui::Layout &layout, bContext * /*C*/, PointerRNA *ptr)
{
  layout.use_property_split_set(true);
  layout.use_property_decorate_set(false);
  layout.prop(ptr, "value", UI_ITEM_NONE, "Value", ICON_NONE);
}

static void register_node_type_netlist_constant()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeConstant"_ustr);

  ntype.ui_name = "Constant";
  ntype.ui_description = "Provide a constant binary signal";
  ntype.nclass = NODE_CLASS_INPUT;
  ntype.declare = node_declare_constant;
  ntype.poll = netlist_node_poll;
  ntype.draw_buttons = node_layout_constant;

  node_netlist_type_storage(ntype);
  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_constant)

}  // namespace blender::nodes::node_netlist_basic_cc
