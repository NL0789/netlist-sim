/* SPDX-FileCopyrightText: 2001-2002 NaN Holding BV. All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edtransform
 */

#include "BLI_listbase.h"
#include "BLI_math_matrix.h"
#include "BLI_math_vector.h"

#include "BKE_context.hh"
#include "BKE_global.hh"
#include "BKE_layer.hh"
#include "BKE_screen.hh"
#include "BKE_workspace.hh"

#include "GPU_state.hh"

#include "ED_screen.hh"
#include "ED_space_api.hh"



#include "WM_api.hh"
#include "WM_message.hh"

#include "UI_resources.hh"
#include "UI_view2d.hh"

#include "RNA_access.hh"

#include "BLT_translation.hh"

#include "transform.hh"
#include "transform_constraints.hh"
#include "transform_convert.hh"
#include "transform_draw_cursors.hh"
#include "transform_mode.hh"
#include "transform_orientations.hh"
#include "transform_snap.hh"

/* Disabling, since when you type you know what you are doing,
 * and being able to set it to zero is handy. */
// #define USE_NUM_NO_ZERO.

namespace blender::ed::transform {

/* -------------------------------------------------------------------- */
/** \name General Utils
 * \{ */

void transform_view_vector_calc(const TransInfo *t, const float focus[3], float r_vec[3])
{
  if (t->persp != RV3D_ORTHO) {
    sub_v3_v3v3(r_vec, t->viewinv[3], focus);
  }
  else {
    copy_v3_v3(r_vec, t->viewinv[2]);
  }
  normalize_v3(r_vec);
}

bool transdata_check_local_islands(TransInfo *t, short around)
{
  if (t->options & (CTX_CURSOR | CTX_TEXTURE_SPACE)) {
    return false;
  }
  return ((around == V3D_AROUND_LOCAL_ORIGINS) &&
          ELEM(t->obedit_type, OB_MESH, OB_GREASE_PENCIL, OB_CURVES));
}

/** \} */

/* ************************** SPACE DEPENDENT CODE **************************** */

void setTransformViewMatrices(TransInfo * /*t*/)
{
  unit_m4(t->viewmat);
  unit_m4(t->viewinv);
  unit_m4(t->persmat);
  unit_m4(t->persinv);
  t->persp = RV3D_ORTHO;
}

void setTransformViewAspect(TransInfo * /*t*/, float r_aspect[3])
{
  copy_v3_fl(r_aspect, 1.0f);
}

static void convertViewVec2D(View2D *v2d, float r_vec[3], int dx, int dy)
{
  float divx = BLI_rcti_size_x(&v2d->mask);
  float divy = BLI_rcti_size_y(&v2d->mask);

  r_vec[0] = BLI_rctf_size_x(&v2d->cur) * dx / divx;
  r_vec[1] = BLI_rctf_size_y(&v2d->cur) * dy / divy;
  r_vec[2] = 0.0f;
}

void convertViewVec(TransInfo *t, float r_vec[3], double dx, double dy)
{
  if (t->spacetype == SPACE_NODE && t->region) {
    convertViewVec2D(&t->region->v2d, r_vec, int(dx), int(dy));
  }
  else {
    zero_v3(r_vec);
  }
}

void projectFloatViewCenterFallback(TransInfo *t, float adr[2])
{
  if (t->region) {
    adr[0] = t->region->winx / 2.0f;
    adr[1] = t->region->winy / 2.0f;
  }
  else {
    adr[0] = adr[1] = 0.0f;
  }
}

void projectIntViewEx(TransInfo *t,
                      const float vec[3],
                      int adr[2],
                      const eV3DProjTest /*flag*/)
{
  if (t->spacetype == SPACE_NODE && t->view) {
    ui::view2d_view_to_region(
        static_cast<const View2D *>(t->view), vec[0], vec[1], &adr[0], &adr[1]);
  }
  else {
    adr[0] = adr[1] = 0;
  }
}

void projectIntView(TransInfo *t, const float vec[3], int adr[2])
{
  projectIntViewEx(t, vec, adr, V3D_PROJ_TEST_NOP);
}

void projectFloatViewEx(TransInfo *t,
                        const float vec[3],
                        float adr[2],
                        const eV3DProjTest flag)
{
  int int_adr[2];
  projectIntViewEx(t, vec, int_adr, flag);
  adr[0] = float(int_adr[0]);
  adr[1] = float(int_adr[1]);
}

void projectFloatView(TransInfo *t, const float vec[3], float adr[2])
{
  projectFloatViewEx(t, vec, adr, V3D_PROJ_TEST_NOP);
}

void applyAspectRatio(TransInfo * /*t*/, float /*vec*/[2]) {}

void removeAspectRatio(TransInfo * /*t*/, float /*vec*/[2]) {}

static void viewRedrawForce(const bContext *C, TransInfo * /*t*/)
{
  WM_event_add_notifier(C, NC_SPACE | ND_SPACE_NODE_VIEW, nullptr);
}

static void viewRedrawPost(bContext *C, TransInfo *t)
{
  ED_area_status_text(t->area, nullptr);
  WorkSpace *workspace = CTX_wm_workspace(C);
  if (workspace) {
    BKE_workspace_status_clear(workspace);
  }


}

/* ************************************************* */

static bool transform_modal_item_poll(const wmOperator *op, int value)
{
  const TransInfo *t = static_cast<const TransInfo *>(op->customdata);
  switch (value) {
    case TFM_MODAL_CANCEL: {
      /* TODO: Canceling with LMB is not possible when the operator is activated
       * through tweak and the LMB is pressed.
       * Therefore, this item should not appear in the status bar. */
      break;
    }
    case TFM_MODAL_PROPSIZE:
    case TFM_MODAL_PROPSIZE_UP:
    case TFM_MODAL_PROPSIZE_DOWN: {
      if ((t->flag & T_PROP_EDIT) == 0) {
        return false;
      }
      break;
    }
    case TFM_MODAL_AXIS_X:
    case TFM_MODAL_AXIS_Y:
      if (t->flag & T_NO_CONSTRAINT) {
        return false;
      }
      break;
    case TFM_MODAL_CONS_OFF: {
      if ((t->con.mode & CON_APPLY) == 0) {
        return false;
      }
      break;
    }
    case TFM_MODAL_INSERTOFS_TOGGLE_DIR:
    case TFM_MODAL_NODE_ATTACH_ON:
    case TFM_MODAL_NODE_ATTACH_OFF:
    case TFM_MODAL_NODE_FRAME: {
      if (t->spacetype != SPACE_NODE) {
        return false;
      }
      break;
    }
    case TFM_MODAL_TRANSLATE:
    case TFM_MODAL_ROTATE:
    case TFM_MODAL_RESIZE:
    case TFM_MODAL_VERT_EDGE_SLIDE:
    case TFM_MODAL_TRACKBALL:
    case TFM_MODAL_ROTATE_NORMALS:
      return false;
  }
  return true;
}

wmKeyMap *transform_modal_keymap(wmKeyConfig *keyconf)
{
  static const EnumPropertyItem modal_items[] = {
      {TFM_MODAL_CONFIRM, "CONFIRM", 0, "Confirm", ""},
      {TFM_MODAL_CANCEL, "CANCEL", 0, "Cancel", ""},
      {TFM_MODAL_AXIS_X, "AXIS_X", 0, "X Axis", ""},
      {TFM_MODAL_AXIS_Y, "AXIS_Y", 0, "Y Axis", ""},
      {TFM_MODAL_CONS_OFF, "CONS_OFF", 0, "Clear Constraints", ""},
      {TFM_MODAL_SNAP_INV_ON, "SNAP_INV_ON", 0, "Snap Invert", ""},
      {TFM_MODAL_SNAP_INV_OFF, "SNAP_INV_OFF", 0, "Snap Invert (Off)", ""},
      {TFM_MODAL_SNAP_TOGGLE, "SNAP_TOGGLE", 0, "Snap Toggle", ""},
      {NUM_MODAL_INCREMENT_UP, "INCREMENT_UP", 0, "Numinput Increment Up", ""},
      {NUM_MODAL_INCREMENT_DOWN, "INCREMENT_DOWN", 0, "Numinput Increment Down", ""},
      {TFM_MODAL_PROPSIZE_UP, "PROPORTIONAL_SIZE_UP", 0, "Increase Proportional Influence", ""},
      {TFM_MODAL_PROPSIZE_DOWN,
       "PROPORTIONAL_SIZE_DOWN",
       0,
       "Decrease Proportional Influence",
       ""},
      {TFM_MODAL_PROPSIZE, "PROPORTIONAL_SIZE", 0, "Adjust Proportional Influence", ""},
      {TFM_MODAL_INSERTOFS_TOGGLE_DIR,
       "INSERTOFS_TOGGLE_DIR",
       0,
       "Toggle Direction for Node Auto-Offset",
       ""},
      {TFM_MODAL_NODE_ATTACH_ON, "NODE_ATTACH_ON", 0, "Node Attachment", ""},
      {TFM_MODAL_NODE_ATTACH_OFF, "NODE_ATTACH_OFF", 0, "Node Attachment (Off)", ""},
      {TFM_MODAL_PRECISION, "PRECISION", 0, "Precision Mode", ""},
      {TFM_MODAL_NODE_FRAME, "NODE_FRAME", 0, "Attach/Detach Frame", ""},
      {0, nullptr, 0, nullptr, nullptr},
  };

  wmKeyMap *keymap = WM_modalkeymap_ensure(keyconf, "Transform Modal Map", modal_items);
  keymap->poll_modal_item = transform_modal_item_poll;

  /* Default modal map values:
   *
   * \code{.c}
   * WM_modalkeymap_add_item(keymap,
   *                         &(const KeyMapItem_Params){
   *                             .type = EVT_RETKEY,
   *                             .value = KM_PRESS,
   *                             .modifier = KM_ANY,
   *                             .direction = KM_ANY,
   *                         },
   *                         TFM_MODAL_CONFIRM);
   * WM_modalkeymap_add_item(keymap,
   *                         &(const KeyMapItem_Params){
   *                             .type = EVT_ESCKEY,
   *                             .value = KM_PRESS,
   *                             .modifier = KM_ANY,
   *                             .direction = KM_ANY,
   *                         },
   *                         TFM_MODAL_CANCEL);
   * WM_modalkeymap_add_item(keymap,
   *                         &(const KeyMapItem_Params){
   *                             .type = EVT_PAGEUPKEY,
   *                             .value = KM_PRESS,
   *                             .modifier = KM_ANY,
   *                             .direction = KM_ANY,
   *                         },
   *                         TFM_MODAL_AUTOIK_LEN_INC);
   * WM_modalkeymap_add_item(keymap,
   *                         &(const KeyMapItem_Params){
   *                             .type = EVT_PAGEDOWNKEY,
   *                             .value = KM_PRESS,
   *                             .modifier = KM_ANY,
   *                             .direction = KM_ANY,
   *                         },
   *                         TFM_MODAL_AUTOIK_LEN_DEC);
   * WM_modalkeymap_add_item(keymap,
   *                         &(const KeyMapItem_Params){
   *                             .type = EVT_GKEY,
   *                             .value = KM_PRESS,
   *                             .modifier = KM_ANY,
   *                             .direction = KM_ANY,
   *                         },
   *                         TFM_MODAL_TRANSLATE);
   * WM_modalkeymap_add_item(keymap,
   *                         &(const KeyMapItem_Params){
   *                             .type = EVT_RKEY,
   *                             .value = KM_PRESS,
   *                             .modifier = KM_ANY,
   *                             .direction = KM_ANY,
   *                         },
   *                         TFM_MODAL_ROTATE);
   * WM_modalkeymap_add_item(keymap,
   *                         &(const KeyMapItem_Params){
   *                             .type = EVT_SKEY,
   *                             .value = KM_PRESS,
   *                             .modifier = KM_ANY,
   *                             .direction = KM_ANY,
   *                         },
   *                         TFM_MODAL_RESIZE);
   * WM_modalkeymap_add_item(keymap,
   *                         &(const KeyMapItem_Params){
   *                             .type = MIDDLEMOUSE,
   *                             .value = KM_PRESS,
   *                             .modifier = KM_ANY,
   *                             .direction = KM_ANY,
   *                         },
   *                         TFM_MODAL_AUTOCONSTRAINT);
   * WM_modalkeymap_add_item(keymap,
   *                         &(const KeyMapItem_Params){
   *                             .type = MIDDLEMOUSE,
   *                             .value = KM_PRESS,
   *                             .modifier = KM_SHIFT,
   *                             .direction = KM_ANY,
   *                         },
   *                         TFM_MODAL_AUTOCONSTRAINTPLANE);
   * \endcode
   */

  return keymap;
}

static bool transform_event_modal_constraint(TransInfo *t, short modal_type)
{
  if ((t->flag & T_NO_CONSTRAINT) || !(t->flag & T_2D_EDIT)) {
    return false;
  }

  int constraint_new;
  const char *message;
  switch (modal_type) {
    case TFM_MODAL_AXIS_X:
      constraint_new = CON_AXIS0;
      message = IFACE_("along X");
      break;
    case TFM_MODAL_AXIS_Y:
      constraint_new = CON_AXIS1;
      message = IFACE_("along Y");
      break;
    default:
      return false;
  }

  if ((t->con.mode & CON_APPLY) && (t->con.mode & (CON_AXIS0 | CON_AXIS1)) == constraint_new) {
    stopConstraint(t);
  }
  else {
    setUserConstraint(t, constraint_new, message);
  }
  return true;
}

static void tool_settings_update_snap_toggle(TransInfo *t)
{
  bool is_snap_enabled = (t->modifiers & MOD_SNAP) != 0;

  eSnapFlag *snap_flag_ptr;

  wmMsgParams_RNA msg_key_params = {{}};
  msg_key_params.ptr = RNA_pointer_create_discrete(&t->scene->id, RNA_ToolSettings, t->settings);
  if ((snap_flag_ptr = transform_snap_flag_from_spacetype_ptr(t, &msg_key_params.prop)) &&
      (is_snap_enabled != bool(*snap_flag_ptr & SCE_SNAP)))
  {
    SET_FLAG_FROM_TEST(*snap_flag_ptr, is_snap_enabled, SCE_SNAP);
    WM_msg_publish_rna_params(t->mbus, &msg_key_params);
  }
}

wmOperatorStatus transformEvent(TransInfo *t, wmOperator *op, const wmEvent *event)
{
  /* Handle modal numinput events first, if already activated. */
  if (((event->val == KM_PRESS) || (event->type == EVT_MODAL_MAP)) &&
      hasNumInput(&t->num) && handleNumInput(t->context, &(t->num), event))
  {
    t->redraw |= TREDRAW_HARD;
  }
  else if (event->type == MOUSEMOVE) {
    t->mval = float2(event->mval);

    /* Use this for soft redraw. Might cause flicker in object mode. */
    // t->redraw |= TREDRAW_SOFT;
    t->redraw |= TREDRAW_HARD;

    if (t->state == TRANS_STARTING) {
      t->state = TRANS_RUNNING;
    }

    applyMouseInput(t, &t->mouse, t->mval, t->values);

  }
  /* Handle modal keymap first. */
  /* Enforce redraw of transform when modifiers are used. */
  else if (event->type == EVT_MODAL_MAP) {
    switch (event->val) {
      case TFM_MODAL_CANCEL:
        t->state = TRANS_CANCEL;
        break;
      case TFM_MODAL_CONFIRM:
        t->state = TRANS_CONFIRM;
        break;
      case TFM_MODAL_TRANSLATE:
      case TFM_MODAL_ROTATE:
      case TFM_MODAL_RESIZE:
      case TFM_MODAL_TRACKBALL:
      case TFM_MODAL_ROTATE_NORMALS:
      case TFM_MODAL_VERT_EDGE_SLIDE:
        /* The Netlist editor supports translation only. */
        break;
      case TFM_MODAL_SNAP_INV_ON:
        if (!(t->modifiers & MOD_SNAP_INVERT)) {
          t->modifiers |= MOD_SNAP_INVERT;
          transform_snap_flag_from_modifiers_set(t);
          t->redraw |= TREDRAW_HARD;
        }
        break;
      case TFM_MODAL_SNAP_INV_OFF:
        if (t->modifiers & MOD_SNAP_INVERT) {
          t->modifiers &= ~MOD_SNAP_INVERT;
          transform_snap_flag_from_modifiers_set(t);
          t->redraw |= TREDRAW_HARD;
        }
        break;
      case TFM_MODAL_SNAP_TOGGLE:
        t->modifiers ^= MOD_SNAP;
        transform_snap_flag_from_modifiers_set(t);
        tool_settings_update_snap_toggle(t);
        t->redraw |= TREDRAW_HARD;
        break;
      case TFM_MODAL_AXIS_X:
      case TFM_MODAL_AXIS_Y:
        if (transform_event_modal_constraint(t, event->val)) {
          t->redraw |= TREDRAW_HARD;
        }
        break;
      case TFM_MODAL_CONS_OFF:
        if ((t->flag & T_NO_CONSTRAINT) == 0) {
          stopConstraint(t);
          t->redraw |= TREDRAW_HARD;
        }
        break;
      case TFM_MODAL_PROPSIZE:
        /* MOUSEPAN usage... */
        if (t->flag & T_PROP_EDIT) {
          float fac = 1.0f + 0.005f * (event->xy[1] - event->prev_xy[1]);
          t->prop_size *= fac;
          t->prop_size = max_ff(min_ff(t->prop_size, T_PROP_SIZE_MAX), T_PROP_SIZE_MIN);
          calculatePropRatio(t);
          t->redraw |= TREDRAW_HARD;
        }
        break;
      case TFM_MODAL_PROPSIZE_UP:
        if (t->flag & T_PROP_EDIT) {
          t->prop_size *= (t->modifiers & MOD_PRECISION) ? 1.01f : 1.1f;
          t->prop_size = min_ff(t->prop_size, T_PROP_SIZE_MAX);
          calculatePropRatio(t);
          t->redraw |= TREDRAW_HARD;
        }
        break;
      case TFM_MODAL_PROPSIZE_DOWN:
        if (t->flag & T_PROP_EDIT) {
          t->prop_size /= (t->modifiers & MOD_PRECISION) ? 1.01f : 1.1f;
          t->prop_size = max_ff(t->prop_size, T_PROP_SIZE_MIN);
          calculatePropRatio(t);
          t->redraw |= TREDRAW_HARD;
        }
        break;
      case TFM_MODAL_INSERTOFS_TOGGLE_DIR:
        if (t->spacetype == SPACE_NODE) {
          SpaceNode *snode = static_cast<SpaceNode *>(t->area->spacedata.first);

          BLI_assert(t->area->spacetype == t->spacetype);

          if (snode->insert_ofs_dir == SNODE_INSERTOFS_DIR_RIGHT) {
            snode->insert_ofs_dir = SNODE_INSERTOFS_DIR_LEFT;
          }
          else if (snode->insert_ofs_dir == SNODE_INSERTOFS_DIR_LEFT) {
            snode->insert_ofs_dir = SNODE_INSERTOFS_DIR_RIGHT;
          }
          else {
            BLI_assert(0);
          }

          t->redraw |= TREDRAW_SOFT;
        }
        break;
      case TFM_MODAL_NODE_ATTACH_ON:
        t->modifiers |= MOD_NODE_ATTACH;
        t->redraw |= TREDRAW_HARD;
        break;
      case TFM_MODAL_NODE_ATTACH_OFF:
        t->modifiers &= ~MOD_NODE_ATTACH;
        t->redraw |= TREDRAW_HARD;
        break;
      case TFM_MODAL_NODE_FRAME:
        t->modifiers |= MOD_NODE_FRAME;
        t->redraw |= TREDRAW_HARD;
        break;

      case TFM_MODAL_PRECISION:
        if (event->prev_val == KM_PRESS) {
          t->modifiers |= MOD_PRECISION;
          /* Mouse position during Snap to Grid is not affected by precision. */
          if (!(transform_snap_is_active(t) && validSnap(t) &&
                t->tsnap.target_type == SCE_SNAP_TO_GRID))
          {
            t->mouse.precision = true;
          }

          t->redraw |= TREDRAW_HARD;
        }
        else if (event->prev_val == KM_RELEASE) {
          t->modifiers &= ~MOD_PRECISION;
          t->mouse.precision = false;
          t->redraw |= TREDRAW_HARD;
        }
        break;
      default:
        break;
    }
  }
  /* Else do non-mapped events. */
  else if (event->val == KM_PRESS) {
    switch (event->type) {
      case EVT_CKEY:
        if (event->flag & WM_EVENT_IS_REPEAT) {
          break;
        }
        if (event->modifier & KM_ALT) {
          if (!(t->options & CTX_NO_PET)) {
            t->flag ^= T_PROP_CONNECTED;
            sort_trans_data_dist(t);
            calculatePropRatio(t);
            t->redraw = TREDRAW_HARD;
          }
        }
        break;
      case EVT_OKEY:
        if (event->flag & WM_EVENT_IS_REPEAT) {
          break;
        }
        if ((t->flag & T_PROP_EDIT) && (event->modifier & KM_SHIFT)) {
          t->prop_mode = (t->prop_mode + 1) % PROP_MODE_MAX;
          calculatePropRatio(t);
          t->redraw |= TREDRAW_HARD;
        }
        break;
      case EVT_PADPLUSKEY:
        if ((event->modifier & KM_ALT) && (t->flag & T_PROP_EDIT)) {
          t->prop_size *= (t->modifiers & MOD_PRECISION) ? 1.01f : 1.1f;
          calculatePropRatio(t);
          t->redraw = TREDRAW_HARD;
        }
        break;
      case EVT_PADMINUS:
        if ((event->modifier & KM_ALT) && (t->flag & T_PROP_EDIT)) {
          t->prop_size /= (t->modifiers & MOD_PRECISION) ? 1.01f : 1.1f;
          calculatePropRatio(t);
          t->redraw = TREDRAW_HARD;
        }
        break;
      default:
        break;
    }
  }
  else if (event->val == KM_RELEASE) {
    switch (event->type) {
      default: {
        break;
      }
    }

    /* Confirm transform if launch key is released after mouse move. */
    if ((t->flag & T_RELEASE_CONFIRM) && event->type == t->launch_event) {
      t->state = TRANS_CONFIRM;
    }
  }

  /* Per transform event, if present. */
  if (t->mode_info && t->mode_info->handle_event_fn) {
    t->redraw |= t->mode_info->handle_event_fn(t, event);
  }

  /* Try to init modal numinput now, if possible. */
  if (!t->redraw && ((event->val == KM_PRESS) || (event->type == EVT_MODAL_MAP)) &&
      handleNumInput(t->context, &(t->num), event))
  {
    t->redraw |= TREDRAW_HARD;
  }

  if (t->redraw && !ISMOUSE_MOTION(event->type)) {
    /* The status area is currently also tagged to update by the notifiers in
     * `viewRedrawForce`. However, this may change in the future, and tagging
     * the region twice doesn't add any overhead. */
    WM_window_status_area_tag_redraw(CTX_wm_window(t->context));

    if (!ELEM(t->helpline, HLP_ERROR, HLP_ERROR_DASH)) {
      ED_workspace_status_text(t->context, nullptr);
    }
  }

  if (!is_navigating && t->redraw) {
    return wmOperatorStatus(0);
  }
  return OPERATOR_PASS_THROUGH;
}

bool calculateTransformCenter(bContext *C, int centerMode, float cent3d[3], float cent2d[2])
{
  TransInfo *t = MEM_new_zeroed<TransInfo>("TransInfo data");
  bool success;

  t->context = C;

  t->state = TRANS_RUNNING;

  /* Avoid calculating proportional editing. */
  t->options = CTX_NO_PET;

  t->mode = TFM_DUMMY;

  initTransInfo(C, t, nullptr, nullptr);

  /* Avoid doing connectivity lookups (when V3D_AROUND_LOCAL_ORIGINS is set). */
  t->around = V3D_AROUND_CENTER_BOUNDS;

  create_trans_data(C, t); /* Make TransData structs from selection. */

  t->around = centerMode; /* Override user-defined mode. */

  if (t->data_len_all == 0) {
    success = false;
  }
  else {
    success = true;

    calculateCenter(t);

    if (cent2d) {
      copy_v2_v2(cent2d, t->center2d);
    }

    if (cent3d) {
      /* Copy center from constraint center. Transform center can be local. */
      copy_v3_v3(cent3d, t->center_global);
    }
  }

  /* Does insert keyframes, and clears base flags; doesn't read `transdata`. */
  special_aftertrans_update(C, t);

  postTrans(C, t);

  MEM_delete(t);

  return success;
}

static bool transinfo_show_overlay(TransInfo *t, ARegion *region)
{
  return t->spacetype == SPACE_NODE && region == t->region;
}

static void drawTransformView(const bContext * /*C*/, ARegion *region, void *arg)
{
  TransInfo *t = static_cast<TransInfo *>(arg);

  if (!transinfo_show_overlay(t, region)) {
    return;
  }

  GPU_line_width(1.0f);

  drawConstraint(t);

  drawPropCircle(t);


  if (region == t->region && t->mode_info && t->mode_info->draw_fn) {
    t->mode_info->draw_fn(t);
  }
}

/**
 * Just draw a little warning message in the top-right corner of the viewport
 * to warn that auto-keying is enabled.
 */
void saveTransform(bContext *C, TransInfo *t, wmOperator *op)
{
  PropertyRNA *prop;

  if (t->state == TRANS_CANCEL) {
    /* No need to edit operator properties or tool settings if we are canceling the operation.
     * These properties must match the original ones. */
    return;
  }

  /* Save back mode in case we're in the generic operator. */
  if ((prop = RNA_struct_find_property(op->ptr, "mode"))) {
    RNA_property_enum_set(op->ptr, prop, t->mode);
  }

  if ((prop = RNA_struct_find_property(op->ptr, "value"))) {
    if (RNA_property_array_check(prop)) {
      RNA_property_float_set_array(op->ptr, prop, t->values_final);
    }
    else {
      RNA_property_float_set(op->ptr, prop, t->values_final[0]);
    }
  }

  /* Shear uses offset internally, but the operator property is angle.
   * Convert offset to angle before saving. */
  if (t->mode == TFM_SHEAR) {
    const float angle_rad = atanf(t->values_final[0]);
    RNA_float_set(op->ptr, "angle", angle_rad);
  }

  /* Save snapping settings. */
  if ((prop = RNA_struct_find_property(op->ptr, "snap"))) {

    /* Update the snap toggle in `ToolSettings`. */
    if (
        /* Update only if snapping has changed during a modal operation. */
        (t->flag & T_MODAL) &&
        /* Skip updating if the snapping mode does not match the snap types. */
        transformModeUseSnap(t) &&
        /* Skip updating the snap toggle if it was not explicitly set by the user. */
        !(t->modifiers & MOD_SNAP_FORCED) &&
        /* Skip updating the snap toggle if snapping was enabled via operator properties. */
        !RNA_property_is_set(op->ptr, prop))
    {
      tool_settings_update_snap_toggle(t);
    }

    bool is_snap_enabled = (t->modifiers & MOD_SNAP) != 0;
    RNA_property_boolean_set(op->ptr, prop, is_snap_enabled);

    if ((prop = RNA_struct_find_property(op->ptr, "snap_elements"))) {
      RNA_property_enum_set(op->ptr, prop, t->tsnap.mode);
    }
  }

  if ((prop = RNA_struct_find_property(op->ptr, "orient_axis"))) {
    if (t->flag & T_MODAL) {
      if (t->con.mode & CON_APPLY) {
        int orient_axis = constraintModeToIndex(t);
        if (orient_axis != -1) {
          RNA_property_enum_set(op->ptr, prop, orient_axis);
        }
      }
      else {
        RNA_property_enum_set(op->ptr, prop, t->orient_axis);
      }
    }
  }
  if ((prop = RNA_struct_find_property(op->ptr, "orient_axis_ortho"))) {
    if (t->flag & T_MODAL) {
      RNA_property_enum_set(op->ptr, prop, t->orient_axis_ortho);
    }
  }

  if ((prop = RNA_struct_find_property(op->ptr, "orient_type"))) {
    short orient_type_set, orient_type_curr;
    orient_type_set = RNA_property_is_set(op->ptr, prop) ? RNA_property_enum_get(op->ptr, prop) :
                                                           -1;
    orient_type_curr = t->orient[t->orient_curr].type;

    if (!ELEM(orient_type_curr, orient_type_set, V3D_ORIENT_CUSTOM_MATRIX)) {
      RNA_property_enum_set(op->ptr, prop, orient_type_curr);
      orient_type_set = orient_type_curr;
    }

    if ((prop = RNA_struct_find_property(op->ptr, "orient_matrix_type")) &&
        !RNA_property_is_set(op->ptr, prop))
    {
      /* Set the first time to register on redo. */
      RNA_property_enum_set(op->ptr, prop, orient_type_set);
      RNA_float_set_array(op->ptr, "orient_matrix", &t->spacemtx[0][0]);
    }
  }

  if ((prop = RNA_struct_find_property(op->ptr, "constraint_axis"))) {
    bool constraint_axis[3] = {false, false, false};
    if (t->con.mode & CON_APPLY) {
      if (t->con.mode & CON_AXIS0) {
        constraint_axis[0] = true;
      }
      if (t->con.mode & CON_AXIS1) {
        constraint_axis[1] = true;
      }
      if (t->con.mode & CON_AXIS2) {
        constraint_axis[2] = true;
      }
      RNA_property_boolean_set_array(op->ptr, prop, constraint_axis);
    }
    else {
      RNA_property_unset(op->ptr, prop);
    }
  }

}

bool initTransform(bContext *C, TransInfo *t, wmOperator *op, const wmEvent *event, int mode)
{
  int options = CTX_NO_PET;
  PropertyRNA *prop;


  t->context = C;

  /* Added initialize, for external calls to set stuff in TransInfo, like undo string. */

  t->state = TRANS_STARTING;

  if ((prop = RNA_struct_find_property(op->ptr, "view2d_edge_pan")) &&
      RNA_property_is_set(op->ptr, prop))
  {
    if (RNA_property_boolean_get(op->ptr, prop)) {
      options |= CTX_VIEW2D_EDGE_PAN;
    }
  }

  t->options = eTContext(options);

  t->mode = eTfmMode(mode);

  /* Needed to translate tweak events to mouse buttons. */
  t->launch_event = event ? WM_userdef_event_type_from_keymap_type(event->type) : -1;
  t->is_launch_event_drag = event ? (event->val == KM_PRESS_DRAG) : false;

  unit_m3(t->spacemtx);

  initTransInfo(C, t, op, event);

  if (!G.background && t->spacetype == SPACE_NODE) {
    t->draw_handle_view = ED_region_draw_cb_activate(
        t->region->runtime->type, drawTransformView, t, REGION_DRAW_POST_VIEW);
    t->draw_handle_cursor = WM_paint_cursor_activate(
        SPACE_TYPE_ANY, RGN_TYPE_ANY, transform_draw_cursor_poll, transform_draw_cursor_draw, t);
  }

  create_trans_data(C, t); /* Make #TransData structs from selection. */

  if (t->data_len_all == 0) {
    postTrans(C, t);
    return false;
  }

  /* When proportional editing is enabled, data_len_all can be non zero when
   * nothing is selected, if this is the case we can end the transform early.
   *
   * By definition transform-data has selected items in beginning,
   * so only the first item in each container needs to be checked
   * when looking for the presence of selected data. */
  if (t->flag & T_PROP_EDIT) {
    bool has_selected_any = false;
    FOREACH_TRANS_DATA_CONTAINER (t, tc) {
      if (tc->data_len == 0) {
        continue;
      }

      if (!tc->sorted_index_map) {
        BLI_assert_msg(tc->data[0].flag & TD_SELECTED,
                       "Without sorted_index_map, all items are expected to be selected");
        has_selected_any = true;
        break;
      }

      const int first_selected_index = tc->sorted_index_map[0];
      TransData *td = &tc->data[first_selected_index];
      if (td->flag & TD_SELECTED) {
        has_selected_any = true;
        break;
      }
    }

    if (!has_selected_any) {
      postTrans(C, t);
      return false;
    }
  }

  if (event) {
    /* Keymap for shortcut header prints. */
    t->keymap = WM_keymap_active(CTX_wm_manager(C), op->type->modalkeymap);

    /* Stupid code to have Ctrl-Click on gizmo work ok.
     *
     * Do this only for translation/rotation/resize because only these
     * modes are available from gizmo and doing such check could
     * lead to keymap conflicts for other modes (see #31584)
     */
    if (mode == TFM_TRANSLATION) {
      for (const wmKeyMapItem &kmi : t->keymap->items) {
        if (kmi.flag & KMI_INACTIVE) {
          continue;
        }

        if (kmi.propvalue == TFM_MODAL_SNAP_INV_ON && kmi.val == KM_PRESS) {
          if ((ELEM(kmi.type, EVT_LEFTCTRLKEY, EVT_RIGHTCTRLKEY) && (event->modifier & KM_CTRL)) ||
              (ELEM(kmi.type, EVT_LEFTSHIFTKEY, EVT_RIGHTSHIFTKEY) &&
               (event->modifier & KM_SHIFT)) ||
              (ELEM(kmi.type, EVT_LEFTALTKEY, EVT_RIGHTALTKEY) && (event->modifier & KM_ALT)) ||
              ((kmi.type == EVT_OSKEY) && (event->modifier & KM_OSKEY)))
          {
            t->modifiers |= MOD_SNAP_INVERT;
          }
          break;
        }
      }
    }
    if (t->data_type == &TransConvertType_Node) {
      /* Set the initial auto-attach flag based on whether the chosen keymap key is pressed at the
       * start of the operator. */
      t->modifiers |= MOD_NODE_ATTACH;
      for (const wmKeyMapItem &kmi : t->keymap->items) {
        if (kmi.flag & KMI_INACTIVE) {
          continue;
        }

        if (kmi.propvalue == TFM_MODAL_NODE_ATTACH_OFF && kmi.val == KM_PRESS) {
          if ((ELEM(kmi.type, EVT_LEFTCTRLKEY, EVT_RIGHTCTRLKEY) && (event->modifier & KM_CTRL)) ||
              (ELEM(kmi.type, EVT_LEFTSHIFTKEY, EVT_RIGHTSHIFTKEY) &&
               (event->modifier & KM_SHIFT)) ||
              (ELEM(kmi.type, EVT_LEFTALTKEY, EVT_RIGHTALTKEY) && (event->modifier & KM_ALT)) ||
              ((kmi.type == EVT_OSKEY) && (event->modifier & KM_OSKEY)) ||
              ((kmi.type == EVT_HYPER) && (event->modifier & KM_HYPER)))
          {
            t->modifiers &= ~MOD_NODE_ATTACH;
          }
          break;
        }
      }
    }
  }

  initSnapping(t, op); /* Initialize snapping data AFTER mode flags. */

  /* EVIL! pose-mode code can switch translation to rotate when 1 bone is selected.
   * will be removed (ton). */

  /* EVIL2: we gave as argument also texture space context bit... was cleared. */

  /* EVIL3: extend mode for animation editors also switches modes...
   * but is best way to avoid duplicate code. */
  mode = t->mode;

  calculatePropRatio(t);
  calculateCenter(t);

  if (event) {
    /* Initialize accurate transform to settings requested by keymap. */
    bool use_accurate = false;
    if ((prop = RNA_struct_find_property(op->ptr, "use_accurate")) &&
        RNA_property_is_set(op->ptr, prop))
    {
      if (RNA_property_boolean_get(op->ptr, prop)) {
        use_accurate = true;
      }
    }

    initMouseInput(t, &t->mouse, t->center2d, t->mval, use_accurate);
  }

  transform_mode_init(t, op, mode);

  if (t->state == TRANS_CANCEL) {
    postTrans(C, t);
    return false;
  }

  /* Transformation axis from operator. */
  if ((prop = RNA_struct_find_property(op->ptr, "orient_axis")) &&
      RNA_property_is_set(op->ptr, prop))
  {
    t->orient_axis = RNA_property_enum_get(op->ptr, prop);
  }
  if ((prop = RNA_struct_find_property(op->ptr, "orient_axis_ortho")) &&
      RNA_property_is_set(op->ptr, prop))
  {
    t->orient_axis_ortho = RNA_property_enum_get(op->ptr, prop);
  }

  /* Constraint init from operator. */
  if (t->con.mode & CON_APPLY) {
    setUserConstraint(t, t->con.mode, "%s");
  }

  /* Don't write into the values when non-modal because they are already set from operator redo
   * values. */
  if (t->flag & T_MODAL) {
    /* Setup the mouse input with initial values. */
    applyMouseInput(t, &t->mouse, t->mouse.imval, t->values);
  }



  t->context = nullptr;

  return true;
}

void transformApply(bContext *C, TransInfo *t)
{
  t->context = C;

  if (t->redraw == TREDRAW_HARD) {
    selectConstraint(t);
    if (t->mode_info) {
      t->mode_info->transform_fn(t); /* Calls #recalc_data(). */
    }
  }

  if (t->redraw & TREDRAW_SOFT) {
    viewRedrawForce(C, t);
  }

  t->redraw = TREDRAW_NOTHING;

  /* If auto confirm is on, break after one pass. */
  if (t->options & CTX_AUTOCONFIRM) {
    t->state = TRANS_CONFIRM;
  }

  t->context = nullptr;
}

wmOperatorStatus transformEnd(bContext *C, TransInfo *t)
{
  wmOperatorStatus exit_code = OPERATOR_RUNNING_MODAL;

  t->context = C;

  if (!ELEM(t->state, TRANS_STARTING, TRANS_RUNNING)) {
    /* Handle restoring objects. */
    if (t->state == TRANS_CANCEL) {
      exit_code = OPERATOR_CANCELLED;
      restoreTransObjects(t); /* Calls #recalc_data(). */
    }
    else {
      exit_code = OPERATOR_FINISHED;
    }

    /* Does insert keyframes, and clears base flags; doesn't read `transdata`. */
    special_aftertrans_update(C, t);

    /* Free data, also handles overlap [in freeTransCustomData()]. */
    postTrans(C, t);

    /* Send events out for redraws. */
    viewRedrawPost(C, t);

    viewRedrawForce(C, t);

  }

  t->context = nullptr;

  return exit_code;
}

bool checkUseAxisMatrix(TransInfo *t)
{
  /* Currently only checks for editmode. */
  if (t->flag & T_EDIT) {
    if ((t->around == V3D_AROUND_LOCAL_ORIGINS) &&
        ELEM(t->obedit_type, OB_MESH, OB_CURVES_LEGACY, OB_MBALL, OB_ARMATURE))
    {
      /* Not all editmode supports axis-matrix. */
      return true;
    }
  }

  return false;
}

bool transform_apply_matrix(TransInfo *t, float mat[4][4])
{
  if (t->mode_info && t->mode_info->transform_matrix_fn) {
    t->mode_info->transform_matrix_fn(t, mat);
    return true;
  }
  return false;
}

void transform_final_value_get(const TransInfo *t, float *value, const int value_num)
{
  memcpy(value, t->values_final, sizeof(float) * value_num);
}

void view_vector_calc(const TransInfo *t, const float focus[3], float r_vec[3])
{
  if (t->persp != RV3D_ORTHO) {
    sub_v3_v3v3(r_vec, t->viewinv[3], focus);
  }
  else {
    copy_v3_v3(r_vec, t->viewinv[2]);
  }
  normalize_v3(r_vec);
}

}  // namespace blender::ed::transform
