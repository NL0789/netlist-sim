/* SPDX-FileCopyrightText: 2026 Netlist Tree Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include "BKE_node.hh"

#include "NOD_register.hh"
#include "NOD_socket_declarations.hh"

#include "BLT_translation.hh"

namespace blender::nodes::node_netlist_boolean_cc {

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
/* NOT                                                                  */
/* -------------------------------------------------------------------- */

static void node_declare_not(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("A"_ustr).idname("NodeSocketNetlistSignal");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void register_node_type_netlist_not()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeNot"_ustr);
  ntype.ui_name = "NOT";
  ntype.ui_description = "Bitwise NOT operation";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_not;
  ntype.poll = netlist_node_poll;

  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_not)

/* -------------------------------------------------------------------- */
/* AND                                                                  */
/* -------------------------------------------------------------------- */

static void node_declare_and(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("A"_ustr).idname("NodeSocketNetlistSignal");
  b.add_input<decl::Custom>("B"_ustr).idname("NodeSocketNetlistSignal");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void register_node_type_netlist_and()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeAnd"_ustr);
  ntype.ui_name = "AND";
  ntype.ui_description = "Bitwise AND operation";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_and;
  ntype.poll = netlist_node_poll;

  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_and)

/* -------------------------------------------------------------------- */
/* OR                                                                   */
/* -------------------------------------------------------------------- */

static void node_declare_or(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("A"_ustr).idname("NodeSocketNetlistSignal");
  b.add_input<decl::Custom>("B"_ustr).idname("NodeSocketNetlistSignal");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void register_node_type_netlist_or()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeOr"_ustr);
  ntype.ui_name = "OR";
  ntype.ui_description = "Bitwise OR operation";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_or;
  ntype.poll = netlist_node_poll;

  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_or)

/* -------------------------------------------------------------------- */
/* NAND                                                                 */
/* -------------------------------------------------------------------- */

static void node_declare_nand(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("A"_ustr).idname("NodeSocketNetlistSignal");
  b.add_input<decl::Custom>("B"_ustr).idname("NodeSocketNetlistSignal");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void register_node_type_netlist_nand()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeNand"_ustr);
  ntype.ui_name = "NAND";
  ntype.ui_description = "Bitwise NAND operation";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_nand;
  ntype.poll = netlist_node_poll;

  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_nand)

/* -------------------------------------------------------------------- */
/* XOR                                                                  */
/* -------------------------------------------------------------------- */

static void node_declare_xor(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("A"_ustr).idname("NodeSocketNetlistSignal");
  b.add_input<decl::Custom>("B"_ustr).idname("NodeSocketNetlistSignal");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void register_node_type_netlist_xor()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeXor"_ustr);
  ntype.ui_name = "XOR";
  ntype.ui_description = "Bitwise XOR operation";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_xor;
  ntype.poll = netlist_node_poll;

  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_xor)

/* -------------------------------------------------------------------- */
/* MUX                                                                  */
/* -------------------------------------------------------------------- */

static void node_declare_mux(NodeDeclarationBuilder &b)
{
  b.add_input<decl::Custom>("Choice"_ustr).idname("NodeSocketNetlistSignal");
  b.add_input<decl::Custom>("A"_ustr).idname("NodeSocketNetlistSignal");
  b.add_input<decl::Custom>("B"_ustr).idname("NodeSocketNetlistSignal");
  b.add_output<decl::Custom>("X"_ustr).idname("NodeSocketNetlistSignal");
}

static void register_node_type_netlist_mux()
{
  static bke::bNodeType ntype;

  bke::node_type_base(ntype, "NetlistNodeMux"_ustr);
  ntype.ui_name = "MUX";
  ntype.ui_description = "Select between A and B using the choice signal";
  ntype.nclass = NODE_CLASS_CONVERTER;
  ntype.declare = node_declare_mux;
  ntype.poll = netlist_node_poll;

  bke::node_register_type(ntype);
}

NOD_REGISTER_NODE(register_node_type_netlist_mux)

}  // namespace blender::nodes::node_netlist_boolean_cc
