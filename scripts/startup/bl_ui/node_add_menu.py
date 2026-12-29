# SPDX-FileCopyrightText: 2026 Netlist Tree Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

import bpy
from bpy.types import Menu
from bpy.app.translations import pgettext_n as n_, contexts as i18n_contexts


class NodeMenu(Menu):
    """Shared menu helpers for the Netlist node add menus."""

    main_operator_id = "node.add_node"
    use_transform = True
    pathing_dict = {}

    @classmethod
    def poll(cls, context):
        return context.space_data.type == 'NODE_EDITOR'

    @classmethod
    def node_operator(cls, layout, node_type, *, label=None, poll=None, search_weight=0.0, translate=True):
        if poll is False:
            return None

        bl_rna = bpy.types.Node.bl_rna_get_subclass(node_type)
        if not label:
            label = bl_rna.name if bl_rna else n_("Unknown")
            translate = True

        translation_context = bl_rna.translation_context if bl_rna else i18n_contexts.default
        props = layout.operator(
            cls.main_operator_id,
            text=label,
            text_ctxt=translation_context,
            translate=translate,
            search_weight=search_weight,
        )
        props.type = node_type
        if hasattr(props, "use_transform"):
            props.use_transform = cls.use_transform
        return props

    @classmethod
    def draw_menu(cls, layout, path):
        menu_idname = cls.pathing_dict.get(path)
        if menu_idname:
            layout.menu(menu_idname)


class AddNodeMenu(NodeMenu):
    main_operator_id = "node.add_node"
    use_transform = True


add_base_pathing_dict = {
    "Group": "NODE_MT_group_add",
    "Group/Linked": "NODE_MT_linked_group_add",
    "Layout": "NODE_MT_category_layout",
}


def generate_menu(bl_idname: str, template: Menu, layout_base: Menu, pathing_dict: dict = None):
    return type(bl_idname, (template, layout_base), {
        "bl_idname": bl_idname,
        "pathing_dict": pathing_dict,
    })


def generate_menus(menus: dict, template: Menu, base_dict: dict):
    import copy

    pathing_dict = copy.copy(base_dict)
    generated = tuple(
        generate_menu(bl_idname, template, layout_base, pathing_dict)
        for bl_idname, layout_base in menus.items()
    )
    generate_pathing_dict(pathing_dict, generated)
    return generated


def generate_pathing_dict(pathing_dict, menus):
    for menu in menus:
        menu_path = getattr(menu, "menu_path", menu.bl_label)
        pathing_dict[menu_path] = menu.bl_idname


classes = ()
