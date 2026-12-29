# SPDX-FileCopyrightText: 2025 Blender Foundation
#
# SPDX-License-Identifier: GPL-2.0-or-later

import bpy

from .add_reroutes import *
from .align_selected import *
from .center_selected import *
from .copy_label import *
from .copy_settings import *
from .delete_unused import *
from .detach_outputs import *
from .labels_clear import *
from .labels_modify import *
from .lazy_connect import *
from .link_active_to_selected import *
from .reset_selected import *
from .select_hierarchy import *
from .swap_links import *


#### ------------------------------ REGISTRATION ------------------------------ ####

classes = (
    NODE_OT_add_reroutes,
    NODE_OT_align_selected,
    NODE_OT_center_selected,
    NODE_OT_copy_label,
    NODE_OT_copy_settings,
    NODE_OT_delete_unused,
    NODE_OT_detach_outputs,
    NODE_OT_labels_clear,
    NODE_OT_labels_modify,
    NODE_OT_lazy_connect,
    NODE_OT_link_active_to_selected,
    NODE_OT_merge_selected,
    NODE_OT_reset_selected,
    NODE_OT_select_hierarchy,
    NODE_OT_swap_links,

    NODE_OT_lazy_connect_call_inputs_menu,
    NODE_OT_lazy_connect_make_link,

    NODE_MT_lazy_connect_outputs,
    NODE_MT_lazy_connect_inputs,
)


def register():
    for cls in classes:
        bpy.utils.register_class(cls)


def unregister():
    for cls in reversed(classes):
        bpy.utils.unregister_class(cls)
