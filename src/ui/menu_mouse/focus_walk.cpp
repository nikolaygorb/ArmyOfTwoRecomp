#include "ui/menu_mouse/focus_walk.h"

#include "common/pad_state.h"

namespace ao2::ui::menu
{
  namespace
  {
    constexpr uint16_t kStep[kFaces] = {pad_state::kDpadLeft, pad_state::kDpadUp, pad_state::kDpadRight,
                                        pad_state::kDpadDown};
    // Up and down first: from an option a side step changes its value.
    constexpr int kFaceOrder[kFaces] = {1, 3, 0, 2};

    bool CanStep(const Widget &from, int face)
    {
      const bool side = face == 0 || face == 2;
      return !side || from.kind == Kind::kButton;
    }

    // The face of `from` the D-pad takes to `target`, -1 if none.
    int StepTo(const uint8_t *base, const Widget &from, uint32_t target)
    {
      for (const int face : kFaceOrder)
      {
        if (CanStep(from, face) && NavigationTarget(base, from.object, face) == target)
        {
          return face;
        }
      }
      return -1;
    }
  } // namespace

  void WalkTo(PPCContext &ctx, uint8_t *base, const Menu &menu, const Widget &target,
              PadPresses &presses)
  {
    const Widget *focused = nullptr;
    for (const Widget &w : menu.widgets)
    {
      if (IsFocused(base, w.object))
      {
        focused = &w;
        break;
      }
    }
    if (focused && focused->object == target.object)
    {
      return;
    }
    if (focused)
    {
      if (const int face = StepTo(base, *focused, target.object); face >= 0)
      {
        presses.Press(kStep[face]);
        return;
      }
    }
    for (const Widget &w : menu.widgets)
    {
      if (w.object == target.object)
      {
        continue;
      }
      if (const int face = StepTo(base, w, target.object); face >= 0)
      {
        Focus(ctx, base, w.object);
        presses.Press(kStep[face]);
        return;
      }
    }
    Focus(ctx, base, target.object);
  }
} // namespace ao2::ui::menu
