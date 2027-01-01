/* SPDX-FileCopyrightText: 2024 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 */


#include "BKE_context.hh"
#include "BKE_report.hh"

#include "BLI_math_vector.h"

#include "BLF_api.hh"
#include "BLT_translation.hh"

#include "DNA_space_types.h"


#include "WM_api.hh"

#include "UI_interface_layout.hh"
#include "interface_intern.hh"

namespace blender::ui {

/* Maximum width for a Status Bar report */
#define REPORT_BANNER_MAX_WIDTH (800.0f * UI_SCALE_FAC)

void uiTemplateReportsBanner(Layout *layout, bContext *C)
{
  ReportList *reports = CTX_wm_reports(C);
  Report *report = BKE_reports_last_displayable(reports);
  const uiStyle *style = style_get();

  Button *but;

  /* if the report display has timed out, don't show */
  if (!reports->reporttimer) {
    return;
  }

  ReportTimerInfo *rti = static_cast<ReportTimerInfo *>(reports->reporttimer->customdata);

  if (!rti || rti->widthfac == 0.0f || !report) {
    return;
  }

  Layout &ui_abs = layout->absolute(false);
  Block *block = ui_abs.block();
  EmbossType previous_emboss = block_emboss_get(block);

  uchar report_icon_color[4];
  uchar report_text_color[4];

  theme::get_color_type_4ubv(
      icon_colorid_from_report_type(report->type), SPACE_INFO, report_icon_color);
  theme::get_color_type_4ubv(
      UI_text_colorid_from_report_type(report->type), SPACE_INFO, report_text_color);
  report_text_color[3] = 255; /* This theme color is RGB only, so have to set alpha here. */

  if (rti->flash_progress <= 1.0) {
    /* Flash report briefly according to progress through fade-out duration. */
    const int brighten_amount = int(32 * (1.0f - rti->flash_progress));
    add_v3_uchar_clamped(report_icon_color, brighten_amount);
  }

  fontstyle_set(&style->widget);
  int width = BLF_width(style->widget.uifont_id, report->message, report->len);
  width = min_ii(width, int(REPORT_BANNER_MAX_WIDTH));
  width = min_ii(int(rti->widthfac * width), width);
  width = max_ii(width, 10 * UI_SCALE_FAC);

  block_align_begin(block);

  /* Background for icon. */
  but = uiDefBut(block,
                 ButtonType::Roundbox,
                 "",
                 0,
                 0,
                 UI_UNIT_X + (6 * UI_SCALE_FAC),
                 UI_UNIT_Y,
                 nullptr,
                 0.0f,
                 0.0f,
                 "");
  /* #ButtonType::Roundbox's background color is set in `but->col`. */
  copy_v4_v4_uchar(but->col, report_icon_color);

  /* Background for the rest of the message. */
  but = uiDefBut(block,
                 ButtonType::Roundbox,
                 "",
                 UI_UNIT_X + (6 * UI_SCALE_FAC),
                 0,
                 UI_UNIT_X + width,
                 UI_UNIT_Y,
                 nullptr,
                 0.0f,
                 0.0f,
                 "");
  /* Use icon background at low opacity to highlight, but still contrasting with area TH_TEXT. */
  copy_v3_v3_uchar(but->col, report_icon_color);
  but->col[3] = 64;

  block_align_end(block);
  block_emboss_set(block, EmbossType::None);

  /* The report icon itself. */
  but = uiDefIconButO(block,
                      ButtonType::But,
                      "SCREEN_OT_info_log_show",
                      wm::OpCallContext::InvokeRegionWin,
                      icon_from_report_type(report->type),
                      (3 * UI_SCALE_FAC),
                      0,
                      UI_UNIT_X,
                      UI_UNIT_Y,
                      TIP_("Click to open the info editor"));
  copy_v4_v4_uchar(but->col, report_text_color);

  /* The report message. */
  but = uiDefButO(block,
                  ButtonType::But,
                  "SCREEN_OT_info_log_show",
                  wm::OpCallContext::InvokeRegionWin,
                  report->message,
                  UI_UNIT_X,
                  0,
                  width + UI_UNIT_X,
                  UI_UNIT_Y,
                  TIP_("Show in Info Log"));

  block_emboss_set(block, previous_emboss);
}


}  // namespace blender::ui
