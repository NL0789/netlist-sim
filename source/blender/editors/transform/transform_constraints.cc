/* SPDX-FileCopyrightText: 2001-2002 NaN Holding BV. All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edtransform
 */

#include <algorithm>

#include "BLI_math_matrix.h"
#include "BLI_string_utf8.h"

#include "BLT_translation.hh"

#include "transform.hh"
#include "transform_constraints.hh"

namespace blender::ed::transform {

static void projection_matrix_calc(const TransInfo *t, float r_pmtx[3][3])
{
  unit_m3(r_pmtx);

  if (!(t->con.mode & CON_AXIS0)) {
    zero_v3(r_pmtx[0]);
  }
  if (!(t->con.mode & CON_AXIS1)) {
    zero_v3(r_pmtx[1]);
  }
  if (!(t->con.mode & CON_AXIS2)) {
    zero_v3(r_pmtx[2]);
  }
}

static void applyAxisConstraintVec(const TransInfo *t,
                                   const TransDataContainer * /*tc*/,
                                   const TransData *td,
                                   const float in[3],
                                   float r_out[3])
{
  if (td || !(t->con.mode & CON_APPLY)) {
    copy_v3_v3(r_out, in);
    return;
  }

  mul_v3_m3v3(r_out, t->con.pmtx, in);
}

void setConstraint(TransInfo *t, int mode, const char text[])
{
  BLI_strncpy_utf8(t->con.text + 1, text, sizeof(t->con.text) - 1);
  t->con.mode = eTConstraint(mode);
  projection_matrix_calc(t, t->con.pmtx);

  startConstraint(t);

  t->con.applyVec = applyAxisConstraintVec;
  t->redraw = TREDRAW_HARD;
}

void setUserConstraint(TransInfo *t, int mode, const char text_[])
{
  char text[256];
  SNPRINTF_UTF8(text, text_, IFACE_("Global"));
  setConstraint(t, mode, text);
  t->con.mode |= CON_USER;
}

void startConstraint(TransInfo *t)
{
  t->con.mode |= CON_APPLY;
  *t->con.text = ' ';

  const short dimensions = getConstraintSpaceDimension(t);
  t->num.idx_max = (dimensions > 0) ? std::min<short>(dimensions - 1, t->idx_max) :
                                      t->idx_max;
}

void stopConstraint(TransInfo *t)
{
  t->con.mode &= ~CON_APPLY;
  *t->con.text = '\0';
  t->num.idx_max = t->idx_max;
}

int getConstraintSpaceDimension(const TransInfo *t)
{
  int dimensions = 0;
  dimensions += (t->con.mode & CON_AXIS0) != 0;
  dimensions += (t->con.mode & CON_AXIS1) != 0;
  dimensions += (t->con.mode & CON_AXIS2) != 0;
  return dimensions;
}

}  // namespace blender::ed::transform
