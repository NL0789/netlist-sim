/* SPDX-FileCopyrightText: 2024 Blender Authors
 *
 * SPDX-License-Identifier: GPL-2.0-or-later */

/** \file
 * \ingroup edinterface
 */



#include "UI_interface_layout.hh"
#include "interface_intern.hh"

namespace blender::ui {

void template_icon(Layout *layout, int icon_value, float icon_scale)
{
  Block *block = layout->absolute().block();
  Button *but = uiDefIconBut(block,
                             ButtonType::Label,
                             ICON_X,
                             0,
                             0,
                             UI_UNIT_X * icon_scale,
                             UI_UNIT_Y * icon_scale,
                             nullptr,
                             0.0,
                             0.0,
                             "");
  def_but_icon(but, icon_value, UI_HAS_ICON | BUT_ICON_PREVIEW);
}

}  // namespace blender::ui
