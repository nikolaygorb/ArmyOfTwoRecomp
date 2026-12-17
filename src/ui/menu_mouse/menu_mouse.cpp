#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <vector>

#include "common/pad_poll.h"
#include "common/pad_state.h"
#include "mouse/menu_pointer.h"
#include "ui/menu_mouse/focus_walk.h"
#include "ui/menu_mouse/front_end_quads.h"
#include "ui/menu_mouse/menu_widgets.h"
#include "ui/menu_mouse/pad_presses.h"
#include "ui/menu_state.h"

// The mouse in the game's menus, which only ever saw a pad: pointing takes the
// focus to a widget, a click presses A on it (D-pad left / right on an option),
// the right button is B, the wheel the D-pad. The presses go into the first
// player's pad reads.
namespace
{
  namespace menu = ao2::ui::menu;
  namespace pad = ao2::pad_state;

  constexpr float kMenuWidth = 1280.0f, kMenuHeight = 720.0f;
  // On the front end's texture a point near a widget counts: its piece of paper
  // reaches past the text (texels).
  constexpr float kTextureReach = 24.0f;

  using Clock = std::chrono::steady_clock;
  // A click waits this long for its widget to take the focus, then sets it.
  constexpr auto kClickWait = std::chrono::milliseconds(600);

  menu::PadPresses g_presses;
  uint32_t g_hover = 0; // the widget the cursor came onto last

  // A click's press, made once its widget has the focus: never on another one.
  struct Click
  {
    uint32_t widget = 0;
    uint16_t press = 0;
    Clock::time_point deadline{};
  } g_click;

  void Reset()
  {
    g_presses.Clear();
    g_hover = 0;
    g_click = {};
  }

  void PressClick(PPCContext &ctx, uint8_t *base, const menu::Menu &m)
  {
    if (!g_click.widget || !g_presses.Empty())
    {
      return;
    }
    const bool still_there = std::any_of(m.widgets.begin(), m.widgets.end(),
                                         [](const menu::Widget &w) { return w.object == g_click.widget; });
    if (!still_there)
    {
      g_click = {};
      return;
    }
    const bool focused = menu::IsFocused(base, g_click.widget);
    if (!focused && Clock::now() < g_click.deadline)
    {
      return;
    }
    if (!focused)
    {
      menu::Focus(ctx, base, g_click.widget);
    }
    g_presses.Press(g_click.press);
    g_click = {};
  }

  // The cursor in the menu's space; false where it doesn't show the menu.
  bool CursorIn(const uint8_t *base, const menu::Menu &m, const ao2::mouse::MenuPointerInput &in, float &x,
                float &y)
  {
    if (!m.render_target)
    {
      x = in.x * m.width / kMenuWidth;
      y = in.y * m.height / kMenuHeight;
      return in.inside;
    }
    double u = 0.0, v = 0.0;
    if (!menu::TexturePoint(base, m.render_target, in.frame_x, in.frame_y, u, v))
    {
      return false;
    }
    x = float(u) * m.width;
    y = float(v) * m.height;
    return true;
  }

  void Point(PPCContext &ctx, uint8_t *base, const menu::Menu &m, const ao2::mouse::MenuPointerInput &in)
  {
    float x = 0.0f, y = 0.0f;
    const bool on_menu = CursorIn(base, m, in, x, y);
    const menu::Widget *hit = on_menu ? menu::Hit(m, x, y, m.render_target ? kTextureReach : 0.0f) : nullptr;
    // Only a move points: a cursor resting where the keys moved the focus from
    // leaves it alone.
    if (in.moved)
    {
      if (hit && hit->object != g_hover)
      {
        g_presses.Clear();
        menu::WalkTo(ctx, base, m, *hit, g_presses);
      }
      g_hover = hit ? hit->object : 0;
    }
    if (!in.clicks)
    {
      return;
    }
    if (!hit)
    {
      // The front end's texture where it can't be found: the focused item.
      if (m.render_target && !on_menu)
      {
        g_presses.Press(pad::kButtonA);
      }
      return;
    }
    if (hit->object != g_hover)
    {
      g_presses.Clear();
      menu::WalkTo(ctx, base, m, *hit, g_presses);
      g_hover = hit->object;
    }
    const bool left = x < (hit->x0 + hit->x1) * 0.5f;
    g_click = {hit->object,
               hit->kind == menu::Kind::kButton ? pad::kButtonA
               : left                           ? pad::kDpadLeft
                                                : pad::kDpadRight,
               Clock::now() + kClickWait};
  }

  void OnPadState(PPCContext &ctx, uint8_t *base, uint32_t user, uint32_t state)
  {
    if (user != 0 || !ao2::pad_poll::IsMainThread())
    {
      return;
    }
    std::vector<uint32_t> scenes;
    menu::Menu m;
    if (!ao2::ui::ActiveScenes(base, scenes) || !menu::FindMenu(base, scenes, m))
    {
      ao2::mouse::ReleaseMenuPointer();
      Reset();
      return;
    }
    const auto in = ao2::mouse::PollMenuPointer();
    if (!in)
    {
      Reset();
      return;
    }
    Point(ctx, base, m, *in);
    PressClick(ctx, base, m);
    for (int i = 0; i < in->backs; ++i)
    {
      g_presses.Press(pad::kButtonB);
    }
    for (int i = 0; i < std::abs(in->wheel); ++i)
    {
      g_presses.Press(in->wheel > 0 ? pad::kDpadUp : pad::kDpadDown);
    }
    if (const uint16_t pressed = g_presses.Next())
    {
      pad::SetButtons(ctx, base, state, uint16_t(pad::Buttons(base, state) | pressed));
    }
  }

  const pad::Registration kPadFilter{&OnPadState};
} // namespace
