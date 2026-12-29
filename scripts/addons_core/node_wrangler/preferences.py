# SPDX-FileCopyrightText: 2026 Blender Foundation
#
# SPDX-License-Identifier: GPL-2.0-or-later

import bpy

addon_keymaps = []

# Only shortcuts for operators and menus retained in the Netlist Node Wrangler.
# (identifier, key, action, CTRL, SHIFT, ALT, properties)
kmi_defs = (
    ("node.nw_link_active_to_selected", 'K', 'PRESS', False, False, False,
     (('replace', False), ('use_node_name', False), ('use_outputs_names', False))),
    ("node.nw_link_active_to_selected", 'K', 'PRESS', False, True, False,
     (('replace', True), ('use_node_name', False), ('use_outputs_names', False))),
    ("node.nw_link_active_to_selected", 'QUOTE', 'PRESS', False, False, False,
     (('replace', False), ('use_node_name', True), ('use_outputs_names', False))),
    ("node.nw_link_active_to_selected", 'QUOTE', 'PRESS', False, True, False,
     (('replace', True), ('use_node_name', True), ('use_outputs_names', False))),
    ("node.nw_link_active_to_selected", 'SEMI_COLON', 'PRESS', False, False, False,
     (('replace', False), ('use_node_name', False), ('use_outputs_names', True))),
    ("node.nw_link_active_to_selected", 'SEMI_COLON', 'PRESS', False, True, False,
     (('replace', True), ('use_node_name', False), ('use_outputs_names', True))),
    ("node.nw_clear_label", 'L', 'PRESS', False, False, True, (('option', True),)),
    ("node.nw_modify_labels", 'L', 'PRESS', False, True, True, None),
    ("node.nw_copy_label", 'V', 'PRESS', False, True, False, (('option', 'FROM_ACTIVE'),)),
    ("node.nw_detach_outputs", 'D', 'PRESS', False, True, True, None),
    ("node.nw_select_parent_child", 'RIGHT_BRACKET', 'PRESS', False, False, False, (('option', 'CHILD'),)),
    ("node.nw_select_parent_child", 'LEFT_BRACKET', 'PRESS', False, False, False, (('option', 'PARENT'),)),
    ("node.nw_del_unused", 'X', 'PRESS', False, False, True, None),
    ("node.nw_swap_links", 'S', 'PRESS', False, False, True, None),
    ("node.nw_lazy_connect", 'RIGHTMOUSE', 'PRESS', False, False, True, (('with_menu', False),)),
    ("node.nw_lazy_connect", 'RIGHTMOUSE', 'PRESS', False, True, True, (('with_menu', True),)),
    ("node.nw_align_nodes", 'EQUAL', 'PRESS', False, True, False, None),
    ("node.nw_reset_nodes", 'BACK_SPACE', 'PRESS', False, False, False, None),
    ('wm.call_menu', 'W', 'PRESS', False, True, False, (('name', 'NODE_MT_nw_node_wrangler_menu'),)),
    ('wm.call_menu', 'SLASH', 'PRESS', False, False, False, (('name', 'NODE_MT_nw_add_reroutes_menu'),)),
    ('wm.call_menu', 'NUMPAD_SLASH', 'PRESS', False, False, False, (('name', 'NODE_MT_nw_add_reroutes_menu'),)),
    ('wm.call_menu', 'BACK_SLASH', 'PRESS', False, False, False, (('name', 'NODE_MT_nw_link_active_to_selected_menu'),)),
    ('wm.call_menu', 'C', 'PRESS', False, True, False, (('name', 'NODE_MT_nw_copy_node_properties_menu'),)),
)


def register():
    addon_keymaps.clear()
    keyconfig = bpy.context.window_manager.keyconfigs.addon
    if keyconfig:
        keymap = keyconfig.keymaps.new(name='Node Editor', space_type="NODE_EDITOR")
        for identifier, key, action, ctrl, shift, alt, props in kmi_defs:
            item = keymap.keymap_items.new(identifier, key, action, ctrl=ctrl, shift=shift, alt=alt)
            if props:
                for prop, value in props:
                    setattr(item.properties, prop, value)
            addon_keymaps.append((keymap, item))


def unregister():
    for keymap, item in addon_keymaps:
        keymap.keymap_items.remove(item)
    addon_keymaps.clear()
