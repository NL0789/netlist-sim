/* SPDX-FileCopyrightText: 2001-2002 NaN Holding BV. All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edtransform
 * \brief Netlist node transform data conversion.
 */

#pragma once

#include "transform.hh"

namespace blender::ed::transform {

struct TransConvertTypeInfo {
  int flags; /* #eTFlag. */

  /** Allocate and initialize the transform data. */
  void (*create_trans_data)(bContext *C, TransInfo *t);

  /** Recalculate node data while the transform is active. */
  void (*recalc_data)(TransInfo *t);

  /** Update the node tree when the transform has finished. */
  void (*special_aftertrans_update)(bContext *C, TransInfo *t);
};

int special_transform_moving(TransInfo *t);
void special_aftertrans_update(bContext *C, TransInfo *t);
void create_trans_data(bContext *C, TransInfo *t);
void recalc_data(TransInfo *t);

extern TransConvertTypeInfo TransConvertType_Node;

}  // namespace blender::ed::transform
