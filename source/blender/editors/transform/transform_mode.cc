/* SPDX-FileCopyrightText: 2026 Netlist Tree Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edtransform
 */

#include "DNA_space_types.h"

#include "BLI_utildefines.h"

#include "transform.hh"
#include "transform_orientations.hh"
#include "transform_mode.hh"

namespace blender::ed::transform {

static TransModeInfo *mode_info_get(const int mode)
{
  return mode == TFM_TRANSLATION ? &TransMode_translate : nullptr;
}

void transform_mode_init(TransInfo *t, wmOperator *op, const int mode)
{
  t->mode = eTfmMode(mode);
  t->mode_info = mode_info_get(mode);

  if (t->mode_info) {
    t->flag |= eTFlag(t->mode_info->flags);
    t->mode_info->init_fn(t, op);
  }
}

void transform_mode_default_modal_orientation_set(TransInfo *t, int type)
{
  BLI_assert(ELEM(type, V3D_ORIENT_GLOBAL, V3D_ORIENT_VIEW));

  if (t->is_orient_default_overwrite || !(t->flag & T_MODAL) ||
      t->orient[O_DEFAULT].type == type)
  {
    return;
  }

  View3D *v3d = nullptr;
  RegionView3D *rv3d = nullptr;
  if (type == V3D_ORIENT_VIEW && t->spacetype == SPACE_VIEW3D && t->region &&
      t->region->regiontype == RGN_TYPE_WINDOW)
  {
    v3d = static_cast<View3D *>(t->view);
    rv3d = static_cast<RegionView3D *>(t->region->regiondata);
  }

  t->orient[O_DEFAULT].type = calc_orientation_from_type_ex(*t->bmain,
                                                            t->scene,
                                                            t->view_layer,
                                                            v3d,
                                                            rv3d,
                                                            nullptr,
                                                            nullptr,
                                                            type,
                                                            V3D_AROUND_CENTER_BOUNDS,
                                                            t->orient[O_DEFAULT].matrix);

  if (t->orient_curr == O_DEFAULT) {
    transform_orientations_current_set(t, O_DEFAULT);
  }
}

}  // namespace blender::ed::transform
