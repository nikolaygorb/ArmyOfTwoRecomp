#pragma once

namespace rex::ui
{
  class Window;
}

namespace ao2::ui::skip
{
  // Listens to the window's keys (Enter, Space).
  void Attach(rex::ui::Window *window);
} // namespace ao2::ui::skip
