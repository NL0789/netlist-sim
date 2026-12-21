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

namespace blender::nodes::node_netlist_memory_cc {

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
/* REG                                                                  */
/* -------------------------------------------------------------------- */

static void node_declare_reg(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("A"_ustr).idname("NodeSocketNetlistState");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void register_node_type_netlist_reg()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeReg"_ustr);
  ntype.ui_name = "REG";
  ntype.ui_description = "Output the previous value of the input signal";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_reg;
  ntype.poll = netlist_node_poll;

  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_reg)

/* -------------------------------------------------------------------- */
/* ROM                                                                  */
/* -------------------------------------------------------------------- */

static void node_declare_rom(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("Read Address"_ustr).idname("NodeSocketNetlistSignal");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void node_layout_rom(ui::Layout &layout, bContext * /*C*/, PointerRNA *ptr)
{
  layout.use_property_split_set(true);
  layout.use_property_decorate_set(false);
  layout.prop(ptr, "address_size", UI_ITEM_NONE, "Address Size", ICON_NONE);
  layout.prop(ptr, "word_size", UI_ITEM_NONE, "Word Size", ICON_NONE);
}

static void register_node_type_netlist_rom()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeRom"_ustr);
  ntype.ui_name = "ROM";
  ntype.ui_description = "Read-only memory";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_rom;
  ntype.poll = netlist_node_poll;
  ntype.draw_buttons = node_layout_rom;

  node_netlist_type_storage(ntype);
  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_rom)

/* -------------------------------------------------------------------- */
/* RAM                                                                  */
/* -------------------------------------------------------------------- */

static void node_declare_ram(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("Read Address"_ustr).idname("NodeSocketNetlistSignal");
  b.add_input<decl::Custom>("Write Enable"_ustr).idname("NodeSocketNetlistState");
  b.add_input<decl::Custom>("Write Address"_ustr).idname("NodeSocketNetlistState");
  b.add_input<decl::Custom>("Write Data"_ustr).idname("NodeSocketNetlistState");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void node_layout_ram(ui::Layout &layout, bContext * /*C*/, PointerRNA *ptr)
{
  layout.use_property_split_set(true);
  layout.use_property_decorate_set(false);
  layout.prop(ptr, "address_size", UI_ITEM_NONE, "Address Size", ICON_NONE);
  layout.prop(ptr, "word_size", UI_ITEM_NONE, "Word Size", ICON_NONE);
}

static void register_node_type_netlist_ram()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeRam"_ustr);
  ntype.ui_name = "RAM";
  ntype.ui_description = "Random-access memory with read and write ports";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_ram;
  ntype.poll = netlist_node_poll;
  ntype.draw_buttons = node_layout_ram;

  node_netlist_type_storage(ntype);
  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_ram)

}  // namespace blender::nodes::node_netlist_memory_cc
