/* SPDX-FileCopyrightText: 2008 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup spapi
 */

#include <cstdlib>

#include "MEM_guardedalloc.h"

#include "DNA_windowmanager_types.h"

#include "BLI_listbase.h"

#include "BKE_context.hh"
#include "BKE_screen.hh"

#include "GPU_state.hh"

#include "UI_interface.hh"
#include "UI_view2d.hh"

#include "ED_asset.hh"
#include "ED_fileselect.hh"
#include "ED_gizmo_library.hh"
#include "ED_node.hh"
#include "ED_screen.hh"
#include "ED_space_api.hh"
#include "ED_transform.hh"
#include "ED_util.hh"

#include "io_ops.hh"

namespace blender {

void ED_spacetypes_init()
{
  using namespace blender::ed;
  /* UI unit is a variable, may be used in some space type initialization. */
  U.widget_unit = 20;

  ED_spacetype_outliner();
  ED_spacetype_node();
  ED_spacetype_file();
  ED_spacetype_text();
  ED_spacetype_topbar();

  /* Register only the shared operators required by the retained editors. */
  ED_operatortypes_workspace();
  ED_operatortypes_screen();
  asset::operatortypes_asset();
  ED_operatortypes_edutils();

  ui::ED_operatortypes_view2d();
  ui::operatortypes_ui();
  ED_screen_user_menu_register();
  ui::uilisttypes_ui();

  /* Generic gizmos used by the retained editors. */
  ED_gizmotypes_button_2d();
  ED_gizmotypes_dial_3d();
  ED_gizmotypes_move_3d();
  ED_gizmotypes_arrow_3d();
  ED_gizmotypes_preselect_3d();
  ED_gizmotypes_primitive_3d();
  ED_gizmotypes_blank_3d();
  ED_gizmotypes_cage_2d();
  ED_gizmotypes_cage_3d();
  ED_gizmotypes_snap_3d();

  /* Register types for operators and gizmos. */
  for (const std::unique_ptr<SpaceType> &type : BKE_spacetypes_list()) {
    /* Initialize gizmo types first, operator types need them. */
    if (type->gizmos) {
      type->gizmos();
    }
    if (type->operatortypes) {
      type->operatortypes();
    }
  }
}

void ED_spacemacros_init()
{
  using namespace blender::ed;
  ED_operatormacros_node();
  ED_operatormacros_file();

  /* Register dropboxes (can use macros). */
  ui::dropboxes_ui();
  for (const std::unique_ptr<SpaceType> &type : BKE_spacetypes_list()) {
    if (type->dropboxes) {
      type->dropboxes();
    }
  }
}

void ED_spacetypes_keymap(wmKeyConfig *keyconf)
{
  using namespace blender::ed;
  ED_keymap_screen(keyconf);
  ui::ED_keymap_view2d(keyconf);
  ui::keymap_ui(keyconf);
  transform::keymap_transform(keyconf);

  for (const std::unique_ptr<SpaceType> &type : BKE_spacetypes_list()) {
    if (type->keymap) {
      type->keymap(keyconf);
    }
  }
}

/* ********************** Custom Draw Call API ***************** */

struct RegionDrawCB {
  RegionDrawCB *next, *prev;

  void (*draw)(const bContext *, ARegion *, void *);
  void *customdata;

  int type;
};

void *ED_region_draw_cb_activate(ARegionType *art,
                                 void (*draw)(const bContext *, ARegion *, void *),
                                 void *customdata,
                                 int type)
{
  RegionDrawCB *rdc = MEM_new_zeroed<RegionDrawCB>(__func__);

  BLI_addtail(&art->drawcalls, rdc);
  rdc->draw = draw;
  rdc->customdata = customdata;
  rdc->type = type;

  return rdc;
}

bool ED_region_draw_cb_exit(ARegionType *art, void *handle)
{
  for (RegionDrawCB &rdc : art->drawcalls) {
    if (&rdc == static_cast<RegionDrawCB *>(handle)) {
      BLI_remlink(&art->drawcalls, &rdc);
      MEM_delete(&rdc);
      return true;
    }
  }
  return false;
}

static void ed_region_draw_cb_draw(const bContext *C, ARegion *region, ARegionType *art, int type)
{
  for (RegionDrawCB &rdc : art->drawcalls.items_mutable()) {
    if (rdc.type == type) {
      rdc.draw(C, region, rdc.customdata);
    }
  }
}

void ED_region_draw_cb_draw(const bContext *C, ARegion *region, int type)
{
  ed_region_draw_cb_draw(C, region, region->runtime->type, type);
}

void ED_region_surface_draw_cb_draw(const bContext *C, ARegionType *art, int type)
{
  ed_region_draw_cb_draw(C, nullptr, art, type);
}

void ED_region_draw_cb_remove_by_type(ARegionType *art, void *draw_fn, void (*free)(void *))
{
  for (RegionDrawCB &rdc : art->drawcalls.items_mutable()) {
    if (rdc.draw == draw_fn) {
      if (free) {
        free(rdc.customdata);
      }
      BLI_remlink(&art->drawcalls, &rdc);
      MEM_delete(&rdc);
    }
  }
}

}  // namespace blender
