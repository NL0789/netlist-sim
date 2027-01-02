/* SPDX-FileCopyrightText: 2023 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edtransform
 */

#include "MEM_guardedalloc.h"


#include "BLI_math_vector.h"
#include "BLI_utildefines.h"

#include "BLT_translation.hh"

#include "BKE_global.hh"

#include "RNA_access.hh"
#include "RNA_define.hh"
#include "RNA_enum_types.hh"

#include "WM_api.hh"
#include "WM_types.hh"


#include "ED_screen.hh"

#include "transform.hh"
#include "transform_convert.hh"

namespace blender {

namespace ed::transform {


static const char OP_TRANSLATION[] = "TRANSFORM_OT_translate";

static void TRANSFORM_OT_translate(wmOperatorType *ot);

}  // namespace ed::transform

const EnumPropertyItem rna_enum_transform_mode_type_items[] = {
    {ed::transform::TFM_INIT, "INIT", 0, "Init", ""},
    {ed::transform::TFM_DUMMY, "DUMMY", 0, "Dummy", ""},
    {ed::transform::TFM_TRANSLATION, "TRANSLATION", 0, "Translation", ""},
    {0, nullptr, 0, nullptr, nullptr},
};

namespace ed::transform {

static void transformops_exit(bContext *C, wmOperator *op)
{

  TransInfo *t = static_cast<TransInfo *>(op->customdata);
  saveTransform(C, t, op);
  MEM_delete(t);
  op->customdata = nullptr;
  G.moving = 0;
}

static int transformops_mode(wmOperator *op)
{
  return STREQ(op->type->idname, OP_TRANSLATION) ? TFM_TRANSLATION :
                                                    RNA_enum_get(op->ptr, "mode");
}

static int transformops_data(bContext *C, wmOperator *op, const wmEvent *event)
{
  int retval = 1;
  if (op->customdata == nullptr) {
    TransInfo *t = MEM_new_zeroed<TransInfo>("TransInfo data2");

    t->undo_name = op->type->name;

    int mode = transformops_mode(op);
    retval = initTransform(C, t, op, event, mode);

    /* Store data. */
    if (retval) {
      G.moving = special_transform_moving(t);
      op->customdata = t;
    }
    else {
      MEM_delete(t);
    }
  }

  return retval; /* Return 0 on error. */
}

static wmOperatorStatus transform_modal(bContext *C, wmOperator *op, const wmEvent *event)
{
  TransInfo *t = static_cast<TransInfo *>(op->customdata);

  t->context = C;
  wmOperatorStatus exit_code = transformEvent(t, op, event);
  t->context = nullptr;

  transformApply(C, t);
  exit_code |= transformEnd(C, t);

  if ((exit_code & OPERATOR_RUNNING_MODAL) == 0) {
    transformops_exit(C, op);
    exit_code &= ~OPERATOR_PASS_THROUGH;
  }

  return exit_code;
}

static void transform_cancel(bContext *C, wmOperator *op)
{
  TransInfo *t = static_cast<TransInfo *>(op->customdata);

  t->state = TRANS_CANCEL;
  transformEnd(C, t);
  transformops_exit(C, op);
}

static wmOperatorStatus transform_exec(bContext *C, wmOperator *op)
{
  TransInfo *t;

  if (!transformops_data(C, op, nullptr)) {
    G.moving = 0;
    return OPERATOR_CANCELLED;
  }

  t = static_cast<TransInfo *>(op->customdata);

  t->options |= CTX_AUTOCONFIRM;

  transformApply(C, t);

  transformEnd(C, t);

  transformops_exit(C, op);


  return OPERATOR_FINISHED;
}

static wmOperatorStatus transform_invoke(bContext *C, wmOperator *op, const wmEvent *event)
{
  if (!transformops_data(C, op, event)) {
    G.moving = 0;
    return OPERATOR_CANCELLED;
  }

  /* When modal, allow 'value' to set initial offset. */
  if ((event == nullptr) && RNA_struct_property_is_set(op->ptr, "value")) {
    return transform_exec(C, op);
  }

  /* Add temp handler. */
  WM_event_add_modal_handler(C, op);

  /* Use when modal input has some transformation to begin with. */
  TransInfo *t = static_cast<TransInfo *>(op->customdata);
  if ((t->flag & T_NO_CURSOR_WRAP) == 0) {
    op->flag |= OP_IS_MODAL_GRAB_CURSOR; /* XXX maybe we want this with the gizmo only? */
  }
  if (UNLIKELY(!is_zero_v4(t->values_modal_offset))) {
    transformApply(C, t);
  }

  return OPERATOR_RUNNING_MODAL;
}

static void transform_properties_register(wmOperatorType *ot)
{
  PropertyRNA *prop;

  RNA_def_boolean_vector(ot->srna, "constraint_axis", 3, nullptr, "Constraint Axis", "");

  prop = RNA_def_boolean(ot->srna, "snap", false, "Use Snapping Options", "");
  RNA_def_property_flag(prop, PROP_HIDDEN);

  prop = RNA_def_property(ot->srna, "center_override", PROP_FLOAT, PROP_XYZ);
  RNA_def_property_array(prop, 3);
  RNA_def_property_flag(prop, PROP_HIDDEN | PROP_SKIP_SAVE);
  RNA_def_property_ui_text(prop, "Center Override", "Force using this center value (when set)");

  prop = RNA_def_boolean(
      ot->srna, "view2d_edge_pan", false, "Edge Pan", "Enable edge panning in 2D view");
  RNA_def_property_flag(prop, PROP_HIDDEN | PROP_SKIP_SAVE);

  prop = RNA_def_boolean(
      ot->srna, "release_confirm", false, "Confirm on Release", "Always confirm operation when releasing button");
  RNA_def_property_flag(prop, PROP_HIDDEN);

  prop = RNA_def_boolean(ot->srna, "use_accurate", false, "Accurate", "Use accurate transformation");
  RNA_def_property_flag(prop, PROP_HIDDEN);
}

static void TRANSFORM_OT_translate(wmOperatorType *ot)
{
  ot->name = "Move";
  ot->description = "Move selected items";
  ot->idname = OP_TRANSLATION;
  ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_BLOCKING;

  ot->invoke = transform_invoke;
  ot->exec = transform_exec;
  ot->modal = transform_modal;
  ot->cancel = transform_cancel;
  ot->poll = ED_operator_active_screen_and_scene;

  RNA_def_float_translation(
      ot->srna, "value", 3, nullptr, -FLT_MAX, FLT_MAX, "Move", "", -FLT_MAX, FLT_MAX);

  WM_operatortype_props_advanced_begin(ot);
  transform_properties_register(ot);
}

static void TRANSFORM_OT_transform(wmOperatorType *ot)
{
  PropertyRNA *prop;

  ot->name = "Transform";
  ot->description = "Transform selected items by mode type";
  ot->idname = "TRANSFORM_OT_transform";
  ot->flag = OPTYPE_REGISTER | OPTYPE_UNDO | OPTYPE_BLOCKING;

  ot->invoke = transform_invoke;
  ot->exec = transform_exec;
  ot->modal = transform_modal;
  ot->cancel = transform_cancel;
  ot->poll = ED_operator_active_screen_and_scene;

  prop = RNA_def_enum(
      ot->srna, "mode", rna_enum_transform_mode_type_items, TFM_TRANSLATION, "Mode", "");
  RNA_def_property_flag(prop, PROP_HIDDEN);

  RNA_def_float_vector(
      ot->srna, "value", 4, nullptr, -FLT_MAX, FLT_MAX, "Values", "", -FLT_MAX, FLT_MAX);

  WM_operatortype_props_advanced_begin(ot);
  transform_properties_register(ot);
}

void transform_operatortypes()
{
  WM_operatortype_append(TRANSFORM_OT_translate);
  WM_operatortype_append(TRANSFORM_OT_transform);
}

void keymap_transform(wmKeyConfig *keyconf)
{
  wmKeyMap *modalmap = transform_modal_keymap(keyconf);
  WM_modalkeymap_assign(modalmap, OP_TRANSLATION);
  WM_modalkeymap_assign(modalmap, "TRANSFORM_OT_transform");
}

}  // namespace ed::transform
}  // namespace blender
