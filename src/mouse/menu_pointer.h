#pragma once

#include <optional>

namespace rex::ui
{
  class Window;
}

namespace ao2::mouse
{
  // What the mouse did since the last poll, for the game's menus.
  struct MenuPointerInput
  {
    // Where it is in the menus' 1280 x 720 picture (the frame's 16:9 middle).
    bool inside = false;
    float x = 0.0f;
    float y = 0.0f;
    // Where it is in the whole picture, 0..1 (the 3D front end is wider than 16:9).
    float frame_x = 0.0f;
    float frame_y = 0.0f;
    bool moved = false;
    int clicks = 0; // left button presses
    int backs = 0;  // right button presses
    int wheel = 0;  // detents, up positive
  };

  // Once the main window exists / before it goes.
  void AttachMenuPointer(rex::ui::Window *window);
  void DetachMenuPointer();

  // Every frame a menu is up (main thread): the cursor is the menus' and shown.
  // Nothing while it can't be (ao2_menu_mouse off, no focus, an overlay).
  std::optional<MenuPointerInput> PollMenuPointer();
  // No menu any more: the mouse goes back to mouse look / mnk.
  void ReleaseMenuPointer();
} // namespace ao2::mouse
