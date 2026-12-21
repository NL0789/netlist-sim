# SPDX-FileCopyrightText: 2026 Netlist Tree Authors
#
# SPDX-License-Identifier: GPL-2.0-or-later

from bl_ui import node_add_menu


# ------------------------------------------------------------------------
# Basic
# ------------------------------------------------------------------------

class NODE_MT_netlist_basic_base(node_add_menu.NodeMenu):
    bl_label = "Interface"

    def draw(self, _context):
        layout = self.layout

        self.node_operator(layout, "NetlistNodeInput")
        self.node_operator(layout, "NetlistNodeOutput")
        self.node_operator(layout, "NetlistNodeConstant")


# ------------------------------------------------------------------------
# Boolean
# ------------------------------------------------------------------------

class NODE_MT_netlist_boolean_base(node_add_menu.NodeMenu):
    bl_label = "Boolean"

    def draw(self, _context):
        layout = self.layout

        self.node_operator(layout, "NetlistNodeNot")
        self.node_operator(layout, "NetlistNodeAnd")
        self.node_operator(layout, "NetlistNodeOr")
        self.node_operator(layout, "NetlistNodeNand")
        self.node_operator(layout, "NetlistNodeXor")
        self.node_operator(layout, "NetlistNodeMux")


# ------------------------------------------------------------------------
# Bus
# ------------------------------------------------------------------------

class NODE_MT_netlist_bus_base(node_add_menu.NodeMenu):
    bl_label = "Bus"

    def draw(self, _context):
        layout = self.layout

        self.node_operator(layout, "NetlistNodeConcat")
        self.node_operator(layout, "NetlistNodeSelect")
        self.node_operator(layout, "NetlistNodeSlice")


# ------------------------------------------------------------------------
# Memory
# ------------------------------------------------------------------------

class NODE_MT_netlist_memory_base(node_add_menu.NodeMenu):
    bl_label = "Memory"

    def draw(self, _context):
        layout = self.layout

        self.node_operator(layout, "NetlistNodeReg")
        self.node_operator(layout, "NetlistNodeRom")
        self.node_operator(layout, "NetlistNodeRam")


# ------------------------------------------------------------------------
# Root Add Menu
# ------------------------------------------------------------------------

class NODE_MT_netlist_all_base(node_add_menu.NodeMenu):
    bl_label = "Netlist"

    def draw(self, _context):
        layout = self.layout

        self.draw_menu(layout, path="Interface")
        self.draw_menu(layout, path="Boolean")
        self.draw_menu(layout, path="Bus")
        self.draw_menu(layout, path="Memory")
        self.draw_menu(layout, path="Groups")

# ------------------------------------------------------------------------
# Groups
# ------------------------------------------------------------------------

class NODE_MT_netlist_groups_base(node_add_menu.NodeMenu):
    bl_label = "Groups"

    def draw(self, _context):
        layout = self.layout

        self.node_operator(layout, "NetlistNodeGroup")

        layout.separator()

        self.node_operator(layout, "NodeGroupInput")
        self.node_operator(layout, "NodeGroupOutput")

# ------------------------------------------------------------------------
# Menu Registration
# ------------------------------------------------------------------------

add_menus = {
    "NODE_MT_netlist_node_basic": NODE_MT_netlist_basic_base,
    "NODE_MT_netlist_node_boolean": NODE_MT_netlist_boolean_base,
    "NODE_MT_netlist_node_bus": NODE_MT_netlist_bus_base,
    "NODE_MT_netlist_node_memory": NODE_MT_netlist_memory_base,
    "NODE_MT_netlist_node_add_all": NODE_MT_netlist_all_base,
    "NODE_MT_netlist_node_groups": NODE_MT_netlist_groups_base,
}

add_menus = node_add_menu.generate_menus(
    add_menus,
    template=node_add_menu.AddNodeMenu,
    base_dict=node_add_menu.add_base_pathing_dict,
)

classes = (
    *add_menus,
)

if __name__ == "__main__":
    from bpy.utils import register_class

    for cls in classes:
        register_class(cls)
