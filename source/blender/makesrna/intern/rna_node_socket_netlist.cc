/* SPDX-FileCopyrightText: 2026 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include <cstring>

#include "BLI_string_ref.hh"
#include "DNA_node_tree_interface_types.h"
#include "DNA_node_types.h"
#include "rna_internal.hh"

namespace blender {

static bNodeSocketValueString *rna_netlist_socket_value(PointerRNA *ptr)
{
  if (StringRef(ptr->type->identifier).startswith("NodeTreeInterfaceSocket")) {
    auto *interface_socket = static_cast<bNodeTreeInterfaceSocket *>(ptr->data);
    return static_cast<bNodeSocketValueString *>(interface_socket->socket_data);
  }

  auto *socket = static_cast<bNodeSocket *>(ptr->data);
  return static_cast<bNodeSocketValueString *>(socket->default_value);
}

void rna_NetlistSocket_default_value_get(PointerRNA *ptr, char *value)
{
  const bNodeSocketValueString *data = rna_netlist_socket_value(ptr);
  const char *stored_value = data ? data->value : "";

  std::memcpy(value, stored_value, std::strlen(stored_value) + 1);
}

int rna_NetlistSocket_default_value_length(PointerRNA *ptr)
{
  const bNodeSocketValueString *data = rna_netlist_socket_value(ptr);
  return data ? int(std::strlen(data->value)) : 0;
}

void rna_NetlistSocket_default_value_set(PointerRNA *ptr, const char *value)
{
  for (const char *character = value; *character != '\0'; character++) {
    if (*character != '0' && *character != '1') {
      return;
    }
  }

  bNodeSocketValueString *data = rna_netlist_socket_value(ptr);
  if (!data) {
    return;
  }

  std::strncpy(data->value, value, sizeof(data->value) - 1);
  data->value[sizeof(data->value) - 1] = '\0';
}

}  // namespace blender
