/* SPDX-FileCopyrightText: 2008 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spnode
 * \brief Node breadcrumbs drawing
 */

#include "BLI_listbase.h"
#include "BLI_vector.hh"

#include "DNA_ID.h"
#include "DNA_node_types.h"
#include "DNA_space_types.h"

#include "BKE_context.hh"

#include "ED_node_c.hh"

#include "RNA_access.hh"
#include "RNA_prototypes.hh"

#include "WM_api.hh"

#include "UI_interface.hh"
#include "UI_resources.hh"

#include "node_intern.hh"

namespace blender::ed::space_node {

static std::function<void(bContext &)> tree_path_handle_func(const int index)
{
  return [index](bContext &C) {
    wmOperatorType *ot = WM_operatortype_find("NODE_OT_tree_path_parent", false);
    PointerRNA op_props = WM_operator_properties_create_ptr(ot);
    RNA_int_set(&op_props, "parent_tree_index", index);
    WM_operator_name_call_ptr(&C, ot, wm::OpCallContext::InvokeDefault, &op_props, nullptr);
    WM_operator_properties_free(&op_props);
  };
}

static void context_path_add_node_tree_and_node_groups(const SpaceNode &snode,
                                                       Vector<ui::ContextPathItem> &path)
{
  for (const auto [index, path_item] : snode.treepath.enumerate()) {
    if (path_item.nodetree == nullptr) {
      continue;
    }

    int icon = ICON_NODETREE;
    if (ID_IS_PACKED(&path_item.nodetree->id)) {
      icon = ICON_PACKAGE;
    }
    else if (ID_IS_LINKED(&path_item.nodetree->id)) {
      icon = ICON_LINKED;
    }
    else if (ID_IS_ASSET(&path_item.nodetree->id)) {
      icon = ICON_ASSET_MANAGER;
    }

    if (&path_item != snode.treepath.last) {
      ui::context_path_add_generic(
          path, *RNA_NodeTree, path_item.nodetree, icon, tree_path_handle_func(index));
    }
    else {
      ui::context_path_add_generic(path, *RNA_NodeTree, path_item.nodetree, icon);
    }
  }
}

Vector<ui::ContextPathItem> context_path_for_space_node(const bContext &C)
{
  SpaceNode *snode = CTX_wm_space_node(&C);
  if (snode == nullptr || !ED_node_is_netlist(snode)) {
    return {};
  }

  Vector<ui::ContextPathItem> context_path;
  context_path_add_node_tree_and_node_groups(*snode, context_path);
  return context_path;
}

}  // namespace blender::ed::space_node
