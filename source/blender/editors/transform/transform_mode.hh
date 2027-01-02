/* SPDX-FileCopyrightText: 2001-2002 NaN Holding BV. All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edtransform
 * \brief transform modes used by different operators.
 */

#pragma once

#include "transform.hh"
namespace blender {

struct bContext;
struct wmOperator;
struct wmEvent;

namespace ed::transform {

struct TransModeInfo {
  int flags; /* #eTFlag. */

  void (*init_fn)(TransInfo *, wmOperator *);

  /** Main transform mode function. */
  void (*transform_fn)(TransInfo *);

  /**
   * Optional callback to transform a single matrix.
   *
   * \note used by the gizmo to transform the matrix used to position it.
   */
  void (*transform_matrix_fn)(TransInfo *, float[4][4]);

  void (*snap_apply_fn)(TransInfo *, float *);

};

/* Mode initialization. */

void transform_mode_init(TransInfo *t, wmOperator *op, int mode);

/* `transform_mode_translate.cc` */

extern TransModeInfo TransMode_translate;

}  // namespace ed::transform
}  // namespace blender
