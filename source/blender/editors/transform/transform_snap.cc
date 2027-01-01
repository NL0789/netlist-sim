/* SPDX-FileCopyrightText: 2001-2002 NaN Holding BV. All rights reserved.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edtransform
 */

#include "BLI_bounds.hh"
#include "BLI_listbase.h"
#include "BLI_math_matrix.h"
#include "BLI_math_rotation.h"
#include "BLI_math_vector.h"
#include "BLI_time.h"

#include "DNA_userdef_types.h"

#include "GPU_immediate.hh"
#include "GPU_matrix.hh"
#include "GPU_state.hh"

#include "BKE_layer.hh"
#include "BKE_object.hh"
#include "BKE_scene.hh"

#include "RNA_access.hh"
#include "RNA_prototypes.hh"

#include "WM_api.hh"

#include "ED_image.hh"
#include "ED_node.hh"
#include "ED_uvedit.hh"

#include "UI_resources.hh"
#include "UI_view2d.hh"


#include "transform.hh"
#include "transform_constraints.hh"
#include "transform_convert.hh"
#include "transform_mode.hh"
#include "transform_snap.hh"

namespace blender::ed::transform {

/* Use half of flt-max so we can scale up without an exception. */

/* -------------------------------------------------------------------- */
/** \name Prototypes
 * \{ */

static void setSnappingCallback(TransInfo *t);


static void snap_source_median_fn(TransInfo *t);
static void snap_source_center_fn(TransInfo *t);
static void snap_source_closest_fn(TransInfo *t);
static void snap_source_active_fn(TransInfo *t);


/** \} */

/* -------------------------------------------------------------------- */
/** \name Implementations
 * \{ */

#if 0
int BIF_snappingSupported(Object *obedit)
{
  int status = 0;

  /* Only support object mesh, armature, curves. */
  if (obedit == nullptr ||
      ELEM(obedit->type, OB_MESH, OB_ARMATURE, OB_CURVES_LEGACY, OB_LATTICE, OB_MBALL))
  {
    status = 1;
  }

  return status;
}
#endif

bool validSnap(const TransInfo *t)
{
  return (t->tsnap.status & (SNAP_TARGET_FOUND | SNAP_SOURCE_FOUND)) ==
         (SNAP_TARGET_FOUND | SNAP_SOURCE_FOUND);
}

void transform_snap_flag_from_modifiers_set(TransInfo *t)
{
  SET_FLAG_FROM_TEST(t->tsnap.flag,
                     (((t->modifiers & (MOD_SNAP | MOD_SNAP_INVERT)) == MOD_SNAP) ||
                      ((t->modifiers & (MOD_SNAP | MOD_SNAP_INVERT)) == MOD_SNAP_INVERT)),
                     SCE_SNAP);
}

bool transform_snap_is_active(const TransInfo *t)
{
  return (t->tsnap.flag & SCE_SNAP) != 0;
}

bool transformModeUseSnap(const TransInfo *t)
{
  return t->mode == TFM_TRANSLATION &&
         (t->settings->snap_transform_mode_flag & SCE_SNAP_TRANSFORM_MODE_TRANSLATE) != 0;
}

static bool doForceIncrementSnap(const TransInfo *t)
{
  return !(t->modifiers & MOD_SNAP_FORCED) && !transformModeUseSnap(t);
}

static bool transform_snap_mixed_is_active(const TransInfo *t)
{
  if (!transform_snap_is_active(t)) {
    return false;
  }

  return (t->tsnap.mode &
          (SCE_SNAP_TO_VERTEX | SCE_SNAP_TO_EDGE | SCE_SNAP_TO_FACE | SCE_SNAP_TO_FACE_MIDPOINT |
           SCE_SNAP_TO_VOLUME | SCE_SNAP_TO_EDGE_MIDPOINT | SCE_SNAP_TO_EDGE_PERPENDICULAR |
           SCE_SNAP_TO_GRID)) != 0;
}

void transform_snap_mixed_apply(TransInfo *t, float *vec)
{
  if (!transform_snap_mixed_is_active(t)) {
    return;
  }

  if (t->tsnap.mode != SCE_SNAP_TO_INCREMENT) {
    if (t->tsnap.snap_source_fn) {
      t->tsnap.snap_source_fn(t);
    }
    if (t->tsnap.snap_target_fn) {
      t->tsnap.snap_target_fn(t, vec);
    }
    if (validSnap(t)) {
      t->mode_info->snap_apply_fn(t, vec);
    }
  }
}

void resetSnapping(TransInfo *t)
{
  t->tsnap.status = SNAP_RESETTED;
  t->tsnap.source_type = SCE_SNAP_TO_NONE;
  t->tsnap.target_type = SCE_SNAP_TO_NONE;
  t->tsnap.mode = SCE_SNAP_TO_NONE;
  t->tsnap.target_operation = SCE_SNAP_TARGET_ALL;
  t->tsnap.source_operation = SCE_SNAP_SOURCE_CLOSEST;
  t->tsnap.last = 0;

  t->tsnap.snapNormal[0] = 0;
  t->tsnap.snapNormal[1] = 0;
  t->tsnap.snapNormal[2] = 0;
}

eSnapFlag *transform_snap_flag_from_spacetype_ptr(TransInfo *t,
                                                  const PropertyRNA **r_prop)
{
  if (t->spacetype != SPACE_NODE) {
    return nullptr;
  }
  if (r_prop) {
    *r_prop = &rna_ToolSettings_use_snap_node;
  }
  return &t->settings->snap_flag_node;
}

static eSnapMode snap_mode_from_spacetype(const TransInfo *t)
{
  return t->spacetype == SPACE_NODE ? eSnapMode(t->settings->snap_node_mode) :
                                      SCE_SNAP_TO_INCREMENT;
}

static void initSnappingMode(TransInfo *t)
{
  if (!transformModeUseSnap(t)) {
    t->modifiers &= ~MOD_SNAP;
  }
  else if (t->flag & T_MODAL) {
    if (t->tsnap.flag & SCE_SNAP) {
      t->modifiers |= MOD_SNAP;
    }
  }
  if (doForceIncrementSnap(t)) {
    t->tsnap.mode = SCE_SNAP_TO_INCREMENT;
  }
}

static void initSnappingMode(TransInfo *t)
{
  if (!transformModeUseSnap(t)) {
    /* In this case, snapping is always disabled by default. */
    t->modifiers &= ~MOD_SNAP;
  }
  else if (t->flag & T_MODAL) {
    /* Use scene defaults only when transform is modal. */
    if (t->tsnap.flag & SCE_SNAP) {
      t->modifiers |= MOD_SNAP;
    }
  }

  if (doForceIncrementSnap(t)) {
    t->tsnap.mode = SCE_SNAP_TO_INCREMENT;
  }

  if (t->spacetype != SPACE_VIEW3D || (t->flag & T_NO_PROJECT)) {
    /* Force project off when not supported. */
    t->tsnap.mode &= ~(SCE_SNAP_INDIVIDUAL_PROJECT | SCE_SNAP_INDIVIDUAL_NEAREST);
  }

  if (t->tsnap.mode & SCE_SNAP_TO_EDGE_PERPENDICULAR) {
    t->flag |= T_DRAW_SNAP_SOURCE;
  }
}

void transform_snap_grid_init(const TransInfo * /*t*/, float r_snap[3], float *r_snap_precision)
{
  r_snap[0] = r_snap[1] = space_node::grid_size_get();
  r_snap[2] = 0.0f;
  *r_snap_precision = 0.1f;
}

void transform_snap_reset_from_mode(TransInfo *t, wmOperator *op)
{
  ToolSettings *ts = t->settings;
  eSnapSourceOP snap_source = eSnapSourceOP(ts->snap_target);

  resetSnapping(t);

  t->tsnap.mode = snap_mode_from_spacetype(t);
  t->tsnap.flag = snap_flag_from_spacetype(t);
  t->tsnap.target_operation = SCE_SNAP_TARGET_ALL;

  initSnappingMode(t);

  /* Overwrite defaults with values ​​in properties. */
  PropertyRNA *prop;
  if (op && (prop = RNA_struct_find_property(op->ptr, "snap"))) {
    if (RNA_property_is_set(op->ptr, prop)) {
      SET_FLAG_FROM_TEST(t->modifiers, RNA_property_boolean_get(op->ptr, prop), MOD_SNAP);
    }

    if ((prop = RNA_struct_find_property(op->ptr, "snap_elements")) &&
        RNA_property_is_set(op->ptr, prop))
    {
      t->tsnap.mode = eSnapMode(RNA_property_enum_get(op->ptr, prop));
    }

    /* TODO(@gfxcoder): Rename `snap_target` to `snap_source` to avoid previous ambiguity of
     * "target" (now, "source" is geometry to be moved and "target" is geometry to which moved
     * geometry is snapped). */
    if ((prop = RNA_struct_find_property(op->ptr, "snap_target")) &&
        RNA_property_is_set(op->ptr, prop))
    {
      snap_source = eSnapSourceOP(RNA_property_enum_get(op->ptr, prop));
    }

    if ((prop = RNA_struct_find_property(op->ptr, "snap_point")) &&
        RNA_property_is_set(op->ptr, prop))
    {
      RNA_property_float_get_array(op->ptr, prop, t->tsnap.snap_target);
      t->modifiers |= MOD_SNAP_FORCED;
      t->tsnap.status |= SNAP_TARGET_FOUND;
    }

    /* Snap align only defined in specific cases. */
    if ((prop = RNA_struct_find_property(op->ptr, "snap_align")) &&
        RNA_property_is_set(op->ptr, prop))
    {
      SET_FLAG_FROM_TEST(t->tsnap.flag, RNA_property_boolean_get(op->ptr, prop), SCE_SNAP_ROTATE);

      RNA_float_get_array(op->ptr, "snap_normal", t->tsnap.snapNormal);
      normalize_v3(t->tsnap.snapNormal);
    }

  }

  t->tsnap.source_operation = snap_source;
  transform_snap_flag_from_modifiers_set(t);
  setSnappingCallback(t);
}

void initSnapping(TransInfo *t, wmOperator *op)
{
  transform_snap_reset_from_mode(t, op);
  transform_snap_grid_init(t, t->snap_spatial, &t->snap_spatial_precision);
  setSnappingCallback(t);

  /* Default increment values. */
  t->increment = float3(1.0f);
  t->increment_precision = 0.1f;
}

void freeSnapping(TransInfo * /*t*/)
{
}

static void setSnappingCallback(TransInfo *t)
{
  t->tsnap.snap_target_fn = nullptr;
  t->tsnap.snap_source_fn = nullptr;
  if (t->spacetype != SPACE_NODE) {
    return;
  }

  switch (t->tsnap.source_operation) {
    case SCE_SNAP_SOURCE_CLOSEST:
      t->tsnap.snap_source_fn = snap_source_closest_fn;
      break;
    case SCE_SNAP_SOURCE_CENTER:
      t->tsnap.snap_source_fn = snap_source_center_fn;
      break;
    case SCE_SNAP_SOURCE_MEDIAN:
    case SCE_SNAP_SOURCE_ACTIVE:
      t->tsnap.snap_source_fn = snap_source_median_fn;
      snap_source_median_fn(t);
      break;
  }
}

void getSnapPoint(const TransInfo *t, float vec[3])
{
  copy_v3_v3(vec, t->tsnap.snap_target);
}

static void snap_grid_uv_apply(TransInfo *t, const float grid_dist[2], float r_out[2])
{
  float3 in;
  convertViewVec(t, in, t->mval[0] - t->center2d[0], t->mval[1] - t->center2d[1]);

  if (t->con.mode & CON_APPLY) {
    /* We need to clear the previous Snap to Grid result,
     * otherwise #t->con.applyVec will have no effect. */
    t->tsnap.target_type = SCE_SNAP_TO_NONE;
    t->tsnap.status &= ~SNAP_TARGET_FOUND;
    transform_constraint_get_nearest(t, in, in);
  }

  const float *center_global = t->center_global;
  for (int i = 0; i < 2; i++) {
    const float iter_fac = grid_dist[i];
    r_out[i] = iter_fac * roundf((in[i] + center_global[i]) / iter_fac);
  }
}

static bool snap_grid_uv(TransInfo *t, float r_val[2])
{
  float grid_dist[2];
  mul_v2_v2v2(grid_dist, t->snap_spatial, t->aspect);
  if (t->modifiers & MOD_PRECISION) {
    mul_v2_fl(grid_dist, t->snap_spatial_precision);
  }

  /* Early bailing out if no need to snap */
  if (is_zero_v2(grid_dist)) {
    return false;
  }

  snap_grid_uv_apply(t, grid_dist, r_val);
  t->tsnap.target_type = SCE_SNAP_TO_GRID;
  return true;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Calc Snap
 * \{ */

void tranform_snap_target_median_calc(const TransInfo *t, float r_median[3])
{
  int i_accum = 0;

  zero_v3(r_median);

  FOREACH_TRANS_DATA_CONTAINER (t, tc) {
    float v[3];
    zero_v3(v);

    int num_selected = 0;
    tc->foreach_index_selected([&](const int i) {
      add_v3_v3(v, tc->data[i].center);
      num_selected++;
    });

    if (num_selected == 0) {
      /* Is this possible? */
      continue;
    }

    mul_v3_fl(v, 1.0 / num_selected);

    if (tc->use_local_mat) {
      mul_m4_v3(tc->mat, v);
    }

    add_v3_v3(r_median, v);
    i_accum++;
  }

  mul_v3_fl(r_median, 1.0 / i_accum);
}

static void snap_source_center_fn(TransInfo *t)
{
  /* Only need to calculate once. */
  if ((t->tsnap.status & SNAP_SOURCE_FOUND) == 0) {
    copy_v3_v3(t->tsnap.snap_source, t->center_global);

    t->tsnap.status |= SNAP_SOURCE_FOUND;
    t->tsnap.source_type = SCE_SNAP_TO_NONE;
  }
}

static void snap_source_active_fn(TransInfo *t)
{
  /* Only need to calculate once. */
  if ((t->tsnap.status & SNAP_SOURCE_FOUND) == 0) {
    if (calculateCenterActive(t, true, t->tsnap.snap_source)) {
      t->tsnap.status |= SNAP_SOURCE_FOUND;
      t->tsnap.source_type = SCE_SNAP_TO_NONE;
    }
    else {
      /* No active, default to median, */
      t->tsnap.source_operation = SCE_SNAP_SOURCE_MEDIAN;
      t->tsnap.snap_source_fn = snap_source_median_fn;
      snap_source_median_fn(t);
    }
  }
}

static void snap_source_median_fn(TransInfo *t)
{
  /* Only need to calculate once. */
  if ((t->tsnap.status & SNAP_SOURCE_FOUND) == 0) {
    tranform_snap_target_median_calc(t, t->tsnap.snap_source);
    t->tsnap.status |= SNAP_SOURCE_FOUND;
    t->tsnap.source_type = SCE_SNAP_TO_NONE;
  }
}

static void snap_source_closest_fn(TransInfo *t)
{
  /* Only valid if a snap point has been selected. */
  if (!(t->tsnap.status & SNAP_TARGET_FOUND)) {
    return;
  }

  if (t->tsnap.target_type == SCE_SNAP_TO_GRID) {
    /* Previously Snap to Grid had its own snap source which was always the result of
     * #snap_source_median_fn. Now this mode shares the same code, so to not change the behavior
     * too much when using Closest, use the transform pivot as the snap source in this case. */
    if (t->tsnap.source_type != SCE_SNAP_TO_POINT) {
      tranform_snap_target_median_calc(t, t->tsnap.snap_source);
      /* Use #SCE_SNAP_TO_POINT to differentiate from 'Closest' bounds and thus avoid recalculating
       * the median center. */
      t->tsnap.source_type = SCE_SNAP_TO_POINT;
    }
  }
  else {
    float dist_closest = 0.0f;
    TransData *closest = nullptr;

    /* Object mode. */
    if (t->options & CTX_OBJECT) {
      FOREACH_TRANS_DATA_CONTAINER (t, tc) {
        tc->foreach_index_selected([&](const int i) {
          TransData *td = &tc->data[i];

          std::optional<Bounds<float3>> bounds;

          if ((t->options & CTX_OBMODE_XFORM_OBDATA) == 0) {
            Object *ob = static_cast<Object *>(td->extra);
            bounds = BKE_object_boundbox_eval_cached_get(ob);
          }

          /* Use bound-box if possible. */
          if (bounds) {
            TransDataExtension *td_ext = &tc->data_ext[i];
            const std::array<float3, 8> bounds_corners = bounds::corners(*bounds);
            int j;

            for (j = 0; j < 8; j++) {
              float loc[3];
              float dist;

              copy_v3_v3(loc, bounds_corners[j]);
              mul_m4_v3(td_ext->obmat, loc);

              dist = t->mode_info->snap_distance_fn(t, loc, t->tsnap.snap_target);

              if ((dist != TRANSFORM_DIST_INVALID) &&
                  (closest == nullptr || fabsf(dist) < fabsf(dist_closest)))
              {
                copy_v3_v3(t->tsnap.snap_source, loc);
                closest = td;
                dist_closest = dist;
              }
            }
          }
          /* Use element center otherwise. */
          else {
            float loc[3];
            float dist;

            copy_v3_v3(loc, td->center);

            dist = t->mode_info->snap_distance_fn(t, loc, t->tsnap.snap_target);

            if ((dist != TRANSFORM_DIST_INVALID) &&
                (closest == nullptr || fabsf(dist) < fabsf(dist_closest)))
            {
              copy_v3_v3(t->tsnap.snap_source, loc);
              closest = td;
            }
          }
        });
      }
    }
    else {
      FOREACH_TRANS_DATA_CONTAINER (t, tc) {
        tc->foreach_index_selected([&](const int i) {
          TransData *td = &tc->data[i];

          float loc[3];
          float dist;

          copy_v3_v3(loc, td->center);

          if (tc->use_local_mat) {
            mul_m4_v3(tc->mat, loc);
          }

          dist = t->mode_info->snap_distance_fn(t, loc, t->tsnap.snap_target);

          if ((dist != TRANSFORM_DIST_INVALID) &&
              (closest == nullptr || fabsf(dist) < fabsf(dist_closest)))
          {
            copy_v3_v3(t->tsnap.snap_source, loc);
            closest = td;
            dist_closest = dist;
          }
        });
      }
    }
  }

  t->tsnap.status |= SNAP_SOURCE_FOUND;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Snap Objects
 * \{ */

/** \name snap Grid
 * \{ */

static void snap_increment_apply(const TransInfo *t, const float loc[3], float r_out[3])
{
  bool use_precision = (t->modifiers & MOD_PRECISION) != 0;

  /* Relative snapping in fixed increments. */
  for (int i = 0; i <= t->idx_max; i++) {
    const float iter_fac = use_precision ? t->increment[i] * t->increment_precision :
                                           t->increment[i];
    if (iter_fac != 0.0f) {
      r_out[i] = iter_fac * roundf(loc[i] / iter_fac);
    }
  }
}

bool transform_snap_increment_ex(const TransInfo *t, bool use_local_space, float *r_val)
{
  if (!transform_snap_is_active(t)) {
    return false;
  }

  if (!(t->tsnap.mode & SCE_SNAP_TO_INCREMENT)) {
    return false;
  }

  if (t->spacetype != SPACE_VIEW3D && validSnap(t)) {
    /* Only do something if using absolute or incremental grid snapping
     * and there is no valid snap point. */
    return false;
  }

  if (use_local_space) {
    mul_m3_v3(t->spacemtx_inv, r_val);
  }

  snap_increment_apply(t, r_val, r_val);

  if (use_local_space) {
    mul_m3_v3(t->spacemtx, r_val);
  }

  return true;
}

bool transform_snap_increment(const TransInfo *t, float *r_val)
{
  return transform_snap_increment_ex(t, false, r_val);
}

float transform_snap_increment_get(const TransInfo *t)
{
  if (transform_snap_is_active(t) && (t->tsnap.mode & (SCE_SNAP_TO_INCREMENT | SCE_SNAP_TO_GRID)))
  {
    return (t->modifiers & MOD_PRECISION) ? t->increment[0] * t->increment_precision :
                                            t->increment[0];
  }

  return 0.0f;
}

/** \} */

/* -------------------------------------------------------------------- */
/** \name Generic callbacks
 * \{ */

float transform_snap_distance_len_squared_fn(TransInfo * /*t*/,
                                             const float p1[3],
                                             const float p2[3])
{
  return len_squared_v3v3(p1, p2);
}

/** \} */

}  // namespace blender::ed::transform
