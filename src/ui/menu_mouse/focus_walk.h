#pragma once

#include <cstdint>

#include <rex/ppc.h>

#include "ui/menu_mouse/menu_widgets.h"
#include "ui/menu_mouse/pad_presses.h"

namespace ao2::ui::menu
{
  // Takes the focus to `target` as the pad would: some menus follow the D-pad's
  // steps, not the focus (the front end's highlight, the weapon upgrades'
  // preview). One step from the focus is pressed; else the focus is put on a
  // neighbour of the target and one step goes in; else it is simply set.
  void WalkTo(PPCContext &ctx, uint8_t *base, const Menu &menu, const Widget &target,
              PadPresses &presses);
} // namespace ao2::ui::menu
