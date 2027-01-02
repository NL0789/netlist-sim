/* SPDX-FileCopyrightText: 2001-2002 NaN Holding BV. All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edtransform
 */

#pragma once

struct TransInfo;

namespace blender::ed::transform {

void setConstraint(TransInfo *t, int mode, const char text[]);
void setUserConstraint(TransInfo *t, int mode, const char text_[]);
void startConstraint(TransInfo *t);
void stopConstraint(TransInfo *t);
int getConstraintSpaceDimension(const TransInfo *t);

}  // namespace blender::ed::transform
