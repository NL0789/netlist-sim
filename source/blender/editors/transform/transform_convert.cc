/* SPDX-FileCopyrightText: 2001-2002 NaN Holding BV. All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edtransform
 */

#include <algorithm>

#include "MEM_guardedalloc.h"

#include "BLI_utildefines.h"

#include "BKE_context.hh"

#include "transform.hh"
#include "transform_convert.hh"

namespace blender::ed::transform {

int special_transform_moving(TransInfo * /*t*/)
{
  /* Netlist node transforms are not object, pose, cursor, or F-curve transforms. */
  return 0;
}

void special_aftertrans_update(bContext *C, TransInfo *t)
{
  if (!t->data_type || !t->data_type->special_aftertrans_update) {
    return;
  }

  BLI_assert(CTX_data_main(t->context) == CTX_data_main(C));
  t->data_type->special_aftertrans_update(C, t);
}

static int countAndCleanTransDataContainer(TransInfo *t)
{
  BLI_assert(ELEM(t->data_len_all, 0, -1));
  t->data_len_all = 0;
  const int data_container_len_orig = t->data_container_len;

  for (TransDataContainer *tc = &t->data_container[t->data_container_len - 1];
       tc >= t->data_container;
       tc--)
  {
    if (tc->data_len == 0) {
      const int index = int(tc - t->data_container);
      if (index + 1 != t->data_container_len) {
        std::swap(t->data_container[index], t->data_container[t->data_container_len - 1]);
      }
      t->data_container_len--;
    }
    else {
      t->data_len_all += tc->data_len;
    }
  }

  if (data_container_len_orig != t->data_container_len) {
    if (t->data_container_len == 0) {
      MEM_SAFE_DELETE(t->data_container);
    }
    else {
      t->data_container = static_cast<TransDataContainer *>(MEM_realloc_uninitialized(
          t->data_container, sizeof(*t->data_container) * t->data_container_len));
    }
  }

  return t->data_len_all;
}

void create_trans_data(bContext *C, TransInfo *t)
{
  t->data_len_all = -1;

  /* The Netlist editor is the only supported transform context in this build. */
  if (t->spacetype != SPACE_NODE) {
    t->data_type = nullptr;
    t->data_len_all = 0;
    return;
  }

  t->data_type = &TransConvertType_Node;
  t->flag |= eTFlag(t->data_type->flags);
  t->data_type->create_trans_data(C, t);

  countAndCleanTransDataContainer(t);

  /* Node transforms do not support proportional editing. */
  t->options |= CTX_NO_PET;
  t->flag &= ~T_PROP_EDIT_ALL;
}

void recalc_data(TransInfo *t)
{
  if (!t->data_type || !t->data_type->recalc_data) {
    return;
  }
  t->data_type->recalc_data(t);
}

}  // namespace blender::ed::transform
