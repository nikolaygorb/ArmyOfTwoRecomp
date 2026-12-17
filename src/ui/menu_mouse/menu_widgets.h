#pragma once

#include <cstdint>
#include <vector>

#include <rex/ppc.h>

// The UE3 menu under the cursor: its scene and the widgets a click can reach.
namespace ao2::ui::menu
{
  enum class Kind
  {
    kButton, // a click is A
    kValue,  // a click is D-pad left or right of its middle (option buttons, sliders)
  };

  struct Widget
  {
    uint32_t object = 0;
    Kind kind = Kind::kButton;
    // Its bounds in the scene's viewport, before its rotation.
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    // The rotation (row vectors, about its top left corner) inverted.
    float inverse[4] = {1.0f, 0.0f, 0.0f, 1.0f};
    float shift_x = 0.0f, shift_y = 0.0f;
  };

  struct Menu
  {
    // Drawn into this texture on the 3D front end (0: on the screen).
    uint32_t render_target = 0;
    float width = 0.0f, height = 0.0f; // the space its widgets are laid out in
    std::vector<Widget> widgets;
  };

  // The top scene that takes input, if it has widgets to point at; false otherwise.
  bool FindMenu(const uint8_t *base, const std::vector<uint32_t> &scenes, Menu &menu);

  // The widget at x, y of the menu's space, else the nearest one within `reach`;
  // nullptr if none.
  const Widget *Hit(const Menu &menu, float x, float y, float reach);

  bool IsFocused(const uint8_t *base, uint32_t widget);
  void Focus(PPCContext &ctx, uint8_t *base, uint32_t widget);

  // UIFACE_Left, Top, Right, Bottom: where the D-pad goes from `widget`.
  constexpr int kFaces = 4;
  uint32_t NavigationTarget(const uint8_t *base, uint32_t widget, int face);
} // namespace ao2::ui::menu
