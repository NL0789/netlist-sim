# SPDX-FileCopyrightText: 2023 Blender Foundation
#
# SPDX-License-Identifier: GPL-2.0-or-later

import bpy
from bpy.types import Panel, Menu
from bpy.props import StringProperty
from bpy.app.translations import contexts as i18n_contexts

from .utils.nodes import NWBaseMenu


def socket_to_icon(socket):
    socket_type = socket.type

    if socket_type == "CUSTOM":
        return "RADIOBUT_OFF"

    if socket_type == "VALUE":
        socket_type = "FLOAT"

    return "NODE_SOCKET_" + socket_type


def drawlayout(context, layout, mode='non-panel'):
    col = layout.column(align=True)
    col.operator("node.nw_detach_outputs", icon='UNLINKED')
    col.operator("node.nw_swap_links")
    col.menu(NWAddReroutesMenu.bl_idname, icon='LAYER_USED')
    col.separator()

    col.menu(NWLinkActiveToSelectedMenu.bl_idname, icon='LINKED')
    col.separator()

    if mode == 'panel':
        row = col.row(align=True)
        row.operator("node.nw_clear_label").option = True
        row.operator("node.nw_modify_labels")
    else:
        col.operator("node.nw_clear_label").option = True
        col.operator("node.nw_modify_labels")

    col.separator()
    col.menu(NWCopyToSelectedMenu.bl_idname)
    col.separator()
    col.operator('node.join', icon='STICKY_UVS_LOC')
    col.separator()
    col.operator("node.nw_align_nodes", icon='CENTER_ONLY')
    col.operator("node.nw_center_nodes", icon='SNAP_FACE_CENTER')
    col.separator()
    col.operator("node.nw_del_unused", icon='CANCEL')


class NodeWranglerPanel(Panel, NWBaseMenu):
    bl_idname = "NODE_PT_nw_node_wrangler"
    bl_space_type = 'NODE_EDITOR'
    bl_label = "Node Wrangler"
    bl_region_type = "UI"
    bl_category = "Node Wrangler"

    prepend: StringProperty(
        name='prepend',
    )
    append: StringProperty()
    remove: StringProperty()

    def draw(self, context):
        self.layout.label(text="(Quick Access: Shift+W)")
        drawlayout(context, self.layout, mode='panel')


#
#  M E N U S
#
class NodeWranglerMenu(Menu, NWBaseMenu):
    bl_idname = "NODE_MT_nw_node_wrangler_menu"
    bl_label = "Node Wrangler"

    def draw(self, context):
        self.layout.operator_context = 'INVOKE_DEFAULT'
        drawlayout(context, self.layout)


class NWCopyToSelectedMenu(Menu, NWBaseMenu):
    bl_idname = "NODE_MT_nw_copy_node_properties_menu"
    bl_label = "Copy to Selected"

    def draw(self, context):
        layout = self.layout
        layout.operator("node.nw_copy_settings", text="Settings from Active")
        layout.menu(NWCopyLabelMenu.bl_idname)


class NWCopyLabelMenu(Menu, NWBaseMenu):
    bl_idname = "NODE_MT_nw_copy_label_menu"
    bl_label = "Copy Label"

    def draw(self, context):
        layout = self.layout
        layout.operator("node.nw_copy_label", text="From Active Node's Label").option = 'FROM_ACTIVE'
        layout.operator("node.nw_copy_label", text="From Linked Node's Label").option = 'FROM_NODE'
        layout.operator("node.nw_copy_label", text="From Linked Output's Name").option = 'FROM_SOCKET'


class NWAddReroutesMenu(Menu, NWBaseMenu):
    bl_idname = "NODE_MT_nw_add_reroutes_menu"
    bl_label = "Add Reroutes"
    bl_description = "Add reroute nodes to selected nodes' outputs"

    def draw(self, context):
        layout = self.layout
        layout.operator("node.nw_add_reroutes", text="To All Outputs").option = 'ALL'
        layout.operator("node.nw_add_reroutes", text="To Loose Outputs").option = 'LOOSE'
        layout.operator("node.nw_add_reroutes", text="To Linked Outputs").option = 'LINKED'


class NWLinkActiveToSelectedMenu(Menu, NWBaseMenu):
    bl_idname = "NODE_MT_nw_link_active_to_selected_menu"
    bl_label = "Link Active to Selected"

    def draw(self, context):
        layout = self.layout
        layout.menu(NWLinkStandardMenu.bl_idname)
        layout.menu(NWLinkUseNodeNameMenu.bl_idname)
        layout.menu(NWLinkUseOutputsNamesMenu.bl_idname)


class NWLinkStandardMenu(Menu, NWBaseMenu):
    bl_idname = "NODE_MT_nw_link_standard_menu"
    bl_label = "To All Selected"

    def draw(self, context):
        layout = self.layout
        props = layout.operator("node.nw_link_active_to_selected", text="Do Not Replace Links")
        props.replace = False
        props.use_node_name = False
        props.use_outputs_names = False
        props = layout.operator("node.nw_link_active_to_selected", text="Replace Links")
        props.replace = True
        props.use_node_name = False
        props.use_outputs_names = False


class NWLinkUseNodeNameMenu(Menu, NWBaseMenu):
    bl_idname = "NODE_MT_nw_link_use_node_name_menu"
    bl_label = "Use Node Name/Label"

    def draw(self, context):
        layout = self.layout
        props = layout.operator("node.nw_link_active_to_selected", text="Do Not Replace Links")
        props.replace = False
        props.use_node_name = True
        props.use_outputs_names = False
        props = layout.operator("node.nw_link_active_to_selected", text="Replace Links")
        props.replace = True
        props.use_node_name = True
        props.use_outputs_names = False


class NWLinkUseOutputsNamesMenu(Menu, NWBaseMenu):
    bl_idname = "NODE_MT_nw_link_use_outputs_names_menu"
    bl_label = "Use Output Names"

    def draw(self, context):
        layout = self.layout
        props = layout.operator("node.nw_link_active_to_selected", text="Do Not Replace Links")
        props.replace = False
        props.use_node_name = False
        props.use_outputs_names = True
        props = layout.operator("node.nw_link_active_to_selected", text="Replace Links")
        props.replace = True
        props.use_node_name = False
        props.use_outputs_names = True


#
#  APPENDAGES TO EXISTING UI
#


def select_parent_children_buttons(self, context):
    layout = self.layout
    layout.operator("node.nw_select_parent_child", text="Select Frame Children").option = 'CHILD'
    layout.operator("node.nw_select_parent_child", text="Select Parent Frame").option = 'PARENT'


def reset_nodes_button(self, context):
    layout = self.layout
    node_active = context.active_node
    node_selected = context.selected_nodes

    # Check if active node is in the selection, ignore some node types
    if len(node_selected) < 1:
        return

    layout.operator("node.nw_reset_nodes", icon="FILE_REFRESH")
    layout.separator()


classes = (
    NodeWranglerPanel,
    NodeWranglerMenu,
    NWCopyToSelectedMenu,
    NWCopyLabelMenu,
    NWAddReroutesMenu,
    NWLinkActiveToSelectedMenu,
    NWLinkStandardMenu,
    NWLinkUseNodeNameMenu,
    NWLinkUseOutputsNamesMenu,
)


def register():
    from bpy.utils import register_class
    for cls in classes:
        register_class(cls)

    bpy.types.NODE_MT_select.append(select_parent_children_buttons)
    bpy.types.NODE_PT_active_node_generic.prepend(reset_nodes_button)
    bpy.types.NODE_MT_node.prepend(reset_nodes_button)


def unregister():
    bpy.types.NODE_MT_select.remove(select_parent_children_buttons)
    bpy.types.NODE_PT_active_node_generic.remove(reset_nodes_button)
    bpy.types.NODE_MT_node.remove(reset_nodes_button)

    from bpy.utils import unregister_class
    for cls in reversed(classes):
        unregister_class(cls)
