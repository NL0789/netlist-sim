/* SPDX-FileCopyrightText: 2026 Netlist Tree Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edtransform
 */

#include "transform.hh"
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

}  // namespace blender::ed::transform
