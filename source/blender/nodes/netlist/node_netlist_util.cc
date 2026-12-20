/* SPDX-FileCopyrightText: 2026 Netlist Tree Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

#include "node_netlist_util.hh"

#include "MEM_guardedalloc.h"

#include "BLI_string.h"

#include "BLO_read_write.hh"

#include "DNA_node_types.h"

namespace blender::nodes {

static void node_storage_free(bNode *node)
{
  NodeNetlistData *storage = static_cast<NodeNetlistData *>(node->storage);
  if (storage == nullptr) {
    return;
  }

  if (storage->signal_name != nullptr) {
    MEM_delete(storage->signal_name);
  }

  if (storage->value != nullptr) {
    MEM_delete(storage->value);
  }

  MEM_delete(storage);
}

static void node_storage_copy(bNodeTree * /*dst_ntree*/,
                              bNode *dest_node,
                              const bNode *src_node)
{
  const NodeNetlistData *source_storage = static_cast<const NodeNetlistData *>(
      src_node->storage);

  if (source_storage == nullptr) {
    dest_node->storage = nullptr;
    return;
  }

  NodeNetlistData *destination_storage = static_cast<NodeNetlistData *>(
      MEM_dupalloc(source_storage));

  if (source_storage->signal_name != nullptr) {
    destination_storage->signal_name = static_cast<char *>(
        MEM_dupalloc(source_storage->signal_name));
  }

  if (source_storage->value != nullptr) {
    destination_storage->value = static_cast<char *>(
        MEM_dupalloc(source_storage->value));
  }

  dest_node->storage = destination_storage;
}

static void node_blend_write(const bNodeTree & /*tree*/,
                             const bNode &node,
                             BlendWriter &writer)
{
  const NodeNetlistData *storage = static_cast<const NodeNetlistData *>(node.storage);

  writer.write_string(storage->signal_name);
  writer.write_string(storage->value);
}

static void node_blend_read(bNodeTree & /*tree*/,
                            bNode &node,
                            BlendDataReader &reader)
{
  NodeNetlistData *storage = static_cast<NodeNetlistData *>(node.storage);

  BLO_read_string(&reader, &storage->signal_name);
  BLO_read_string(&reader, &storage->value);
}

static void node_init(bNodeTree * /*tree*/, bNode *node)
{
  NodeNetlistData *storage = MEM_new<NodeNetlistData>(__func__);

  storage->signal_name = BLI_strdup("");
  storage->value = BLI_strdup("0");

  node->storage = storage;
}

void node_netlist_type_storage(bke::bNodeType &ntype)
{
  ntype.initfunc = node_init;

  bke::node_type_storage(
      ntype, "NodeNetlistData", node_storage_free, node_storage_copy);

  ntype.blend_write_storage_content = node_blend_write;
  ntype.blend_data_read_storage_content = node_blend_read;
}

}  // namespace blender::nodes
