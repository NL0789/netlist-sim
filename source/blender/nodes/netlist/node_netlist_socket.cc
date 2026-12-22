/* SPDX-FileCopyrightText: 2026 Netlist Tree Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include "BKE_node.hh"
#include "BKE_node_runtime.hh"

#include "MEM_guardedalloc.h"

#include "RNA_access.hh"

#include "UI_interface_layout.hh"
#include "UI_resources.hh"

#include "NOD_socket.hh"

#include "node_netlist_socket.hh"

namespace blender {

static void netlist_socket_draw(bContext * /*C*/,
                                ui::Layout *layout,
                                PointerRNA *ptr,
                                PointerRNA * /*node_ptr*/,
                                StringRef text)
{
  bNodeSocket *socket = static_cast<bNodeSocket *>(ptr->data);

  /* Output sockets and linked inputs do not have an editable default value. Match the standard
   * node socket drawing behavior used by Blender's built-in sockets. */
  if (socket->is_output() || (socket->flag & SOCK_HIDE_VALUE) ||
      socket->is_logically_linked())
  {
    layout->label(text, ICON_NONE);
    return;
  }

  layout->prop(ptr, "default_value", UI_ITEM_NONE, text, ICON_NONE);
}

static void netlist_socket_draw_color_simple(const bke::bNodeSocketType * /*type*/,
                                             float *r_color)
{
  /* The node editor expects an RGBA color, not RGB. */
  r_color[0] = 0.10f;
  r_color[1] = 0.55f;
  r_color[2] = 0.75f;
  r_color[3] = 1.0f;
}

static void netlist_socket_interface_draw(ID *id,
                                          bNodeTreeInterfaceSocket *interface_socket,
                                          bContext * /*C*/,
                                          ui::Layout *layout)
{
  const bke::bNodeSocketType *typeinfo = interface_socket->socket_typeinfo();
  PointerRNA ptr = RNA_pointer_create_discrete(id, typeinfo->ext_interface.srna, interface_socket);
  layout->prop(&ptr, "default_value", UI_ITEM_NONE, "", ICON_NONE);
}

static void netlist_socket_interface_init_socket(
    ID * /*id*/,
    const bNodeTreeInterfaceSocket *interface_socket,
    bNode * /*node*/,
    bNodeSocket *sock,
    StringRefNull /*data_path*/)
{
  sock->type = sock->typeinfo->type;

  node_socket_init_default_value_data(
      sock->type, sock->typeinfo->subtype, &sock->default_value);
  node_socket_copy_default_value_data(
      sock->type, sock->default_value, interface_socket->socket_data);
}

static void netlist_socket_interface_from_socket(
    ID * /*id*/,
    bNodeTreeInterfaceSocket *interface_socket,
    const bNode * /*node*/,
    const bNodeSocket *sock)
{
  interface_socket->init_from_socket_instance(sock);
}

static bke::bNodeSocketType *make_netlist_socket_type(const char *socket_idname,
                                                       const char *interface_idname,
                                                       const char *label)
{
  bke::bNodeSocketType *stype = MEM_new<bke::bNodeSocketType>(__func__);
  stype->free_self = [](bke::bNodeSocketType *type) { MEM_delete(type); };

  stype->idname = UString(socket_idname);
  stype->label = label;
  stype->type = SOCK_STRING;
  stype->subtype = PROP_NONE;

  stype->ext_socket.srna = RNA_struct_find(socket_idname);
  BLI_assert(stype->ext_socket.srna != nullptr);
  RNA_struct_blender_type_set(stype->ext_socket.srna, stype);

  stype->ext_interface.srna = RNA_struct_find(interface_idname);
  BLI_assert(stype->ext_interface.srna != nullptr);
  RNA_struct_blender_type_set(stype->ext_interface.srna, stype);

  stype->draw = netlist_socket_draw;
  stype->draw_color_simple = netlist_socket_draw_color_simple;

  stype->interface_draw = netlist_socket_interface_draw;
  stype->interface_init_socket = netlist_socket_interface_init_socket;
  stype->interface_from_socket = netlist_socket_interface_from_socket;

  stype->use_link_limits_of_type = true;
  stype->input_link_limit = 1;
  stype->output_link_limit = 0xFFF;

  return stype;
}

void register_netlist_socket_types()
{
  bke::node_register_socket_type(*make_netlist_socket_type(
      "NodeSocketNetlistSignal",
      "NodeTreeInterfaceSocketNetlistSignal",
      "Netlist Signal"));

  bke::node_register_socket_type(*make_netlist_socket_type(
      "NodeSocketNetlistState",
      "NodeTreeInterfaceSocketNetlistState",
      "Netlist State"));
}

}  // namespace blender
