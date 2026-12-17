#include "ui/menu_mouse/menu_widgets.h"

#include <array>
#include <cmath>

#include "common/guest_call.h"
#include "common/memory.h"
#include "common/ue3/engine.h"
#include "common/ue3/reflect.h"

namespace ao2::ui::menu
{
  namespace
  {
    using mem::IsHeapPointer;
    using mem::LoadF32;
    using mem::LoadU32;

    constexpr uint32_t kSetFocus = 328;              // UIScreenObject vtable: (sender, player index)
    constexpr uint32_t kBestPlayerIndex = 0x828ADE00; // UIScreenObject::GetBestPlayerIndex(this)
    constexpr uint32_t kRotationMatrix = 16;         // UIRotation.TransformMatrix
    constexpr uint32_t kMaxChildren = 256;
    constexpr int kMaxDepth = 8;
    // An option button's arrows are drawn outside its bounds.
    constexpr float kValueArrows = 40.0f;
    constexpr float kFits = 1.05f;

    struct Layout
    {
      int32_t children = -1, state_stack = -1, render_bounds = -1, rotation = -1;
      int32_t input_mode = -1, viewport_size = -1, render_target = -1;
      int32_t navigation = -1, navigation_target = -1, target_x = -1, target_y = -1;
      ue3::Field hidden;

      bool Found() const
      {
        return children >= 0 && state_stack >= 0 && render_bounds >= 0 && rotation >= 0 &&
               input_mode >= 0 && viewport_size >= 0 && render_target >= 0 && navigation >= 0 &&
               navigation_target >= 0 && target_x >= 0 && target_y >= 0 && hidden.IsBool();
      }
    };

    const Layout &Fields(const uint8_t *base)
    {
      static Layout layout;
      if (!layout.Found())
      {
        layout.children = ue3::PropertyOffset(base, "UIScreenObject", "Children");
        layout.state_stack = ue3::PropertyOffset(base, "UIScreenObject", "StateStack");
        layout.hidden = ue3::FindField(base, "UIScreenObject", "bHidden");
        layout.render_bounds = ue3::PropertyOffset(base, "UIObject", "RenderBounds");
        layout.rotation = ue3::PropertyOffset(base, "UIObject", "Rotation");
        layout.input_mode = ue3::PropertyOffset(base, "UIScene", "SceneInputMode");
        layout.viewport_size = ue3::PropertyOffset(base, "UIScene", "CurrentViewportSize");
        layout.render_target = ue3::PropertyOffset(base, "UIScene", "RenderTarget");
        layout.navigation = ue3::PropertyOffset(base, "UIObject", "NavigationTargets");
        layout.navigation_target = ue3::PropertyOffset(base, "UINavigationData", "NavigationTarget");
        layout.target_x = ue3::PropertyOffset(base, "TextureRenderTarget2D", "SizeX");
        layout.target_y = ue3::PropertyOffset(base, "TextureRenderTarget2D", "SizeY");
      }
      return layout;
    }

    // Classes looked up until loaded.
    struct ClassRef
    {
      const char *name;
      Kind kind;
      uint32_t cls = 0;
    };
    std::array<ClassRef, 9> g_focusable{{{"UIOptionButton", Kind::kValue},
                                         {"UISlider", Kind::kValue},
                                         {"UIButton", Kind::kButton},
                                         {"UICheckbox", Kind::kButton},
                                         {"UIToggleButton", Kind::kButton},
                                         {"UIComboBox", Kind::kButton},
                                         {"UIList", Kind::kButton},
                                         {"UIEditBox", Kind::kButton},
                                         {"UINumericEditBox", Kind::kButton}}};

    uint32_t Class(const uint8_t *base, uint32_t &cls, const char *name)
    {
      if (!cls)
      {
        cls = ue3::FindClass(base, name);
      }
      return cls;
    }

    bool InState(const uint8_t *base, const Layout &f, uint32_t widget, uint32_t state_class)
    {
      const uint32_t data = LoadU32(base, widget + uint32_t(f.state_stack));
      const uint32_t count = LoadU32(base, widget + uint32_t(f.state_stack) + 4);
      for (uint32_t i = 0; state_class && IsHeapPointer(data) && i < count && i < 16; ++i)
      {
        if (ue3::IsA(base, LoadU32(base, data + i * 4), state_class))
        {
          return true;
        }
      }
      return false;
    }

    bool Disabled(const uint8_t *base, const Layout &f, uint32_t widget)
    {
      static uint32_t disabled = 0;
      return InState(base, f, widget, Class(base, disabled, "UIState_Disabled"));
    }

    bool Focusable(const uint8_t *base, uint32_t object, Kind &kind)
    {
      for (ClassRef &ref : g_focusable)
      {
        const uint32_t cls = Class(base, ref.cls, ref.name);
        if (cls && ue3::IsA(base, object, cls))
        {
          kind = ref.kind;
          return true;
        }
      }
      return false;
    }

    Widget Read(const uint8_t *base, const Layout &f, uint32_t object, Kind kind)
    {
      Widget w;
      w.object = object;
      w.kind = kind;
      const uint32_t bounds = object + uint32_t(f.render_bounds);
      w.x0 = LoadF32(base, bounds);
      w.y0 = LoadF32(base, bounds + 4);
      w.x1 = LoadF32(base, bounds + 8);
      w.y1 = LoadF32(base, bounds + 12);
      if (kind == Kind::kValue)
      {
        w.x0 -= kValueArrows;
        w.x1 += kValueArrows;
      }
      // x' = x m0 + y m4 + m12, y' = x m1 + y m5 + m13.
      const uint32_t m = object + uint32_t(f.rotation) + kRotationMatrix;
      const float a = LoadF32(base, m), b = LoadF32(base, m + 4);
      const float c = LoadF32(base, m + 16), d = LoadF32(base, m + 20);
      const float det = a * d - b * c;
      if (std::fabs(det) > 0.5f && std::fabs(det) < 2.0f)
      {
        w.inverse[0] = d / det;
        w.inverse[1] = -b / det;
        w.inverse[2] = -c / det;
        w.inverse[3] = a / det;
        w.shift_x = LoadF32(base, m + 48);
        w.shift_y = LoadF32(base, m + 52);
      }
      return w;
    }

    void Collect(const uint8_t *base, const Layout &f, uint32_t object, std::vector<Widget> &out,
                 int depth)
    {
      const uint32_t data = LoadU32(base, object + uint32_t(f.children));
      const uint32_t count = LoadU32(base, object + uint32_t(f.children) + 4);
      for (uint32_t i = 0; IsHeapPointer(data) && i < count && i < kMaxChildren; ++i)
      {
        const uint32_t child = LoadU32(base, data + i * 4);
        if (!IsHeapPointer(child) || ue3::ReadBool(base, child, f.hidden))
        {
          continue;
        }
        Kind kind;
        if (Focusable(base, child, kind) && !Disabled(base, f, child))
        {
          const Widget w = Read(base, f, child, kind);
          if (w.x1 > w.x0 && w.y1 > w.y0)
          {
            out.push_back(w);
          }
        }
        if (depth < kMaxDepth)
        {
          Collect(base, f, child, out, depth + 1);
        }
      }
    }
  } // namespace

  bool FindMenu(const uint8_t *base, const std::vector<uint32_t> &scenes, Menu &menu)
  {
    const Layout &f = Fields(base);
    if (!f.Found())
    {
      return false;
    }
    for (size_t i = scenes.size(); i-- > 0;)
    {
      const uint32_t scene = scenes[i];
      if (base[scene + uint32_t(f.input_mode)] == 0) // INPUTMODE_None
      {
        continue;
      }
      menu = {};
      menu.render_target = LoadU32(base, scene + uint32_t(f.render_target));
      menu.width = LoadF32(base, scene + uint32_t(f.viewport_size));
      menu.height = LoadF32(base, scene + uint32_t(f.viewport_size) + 4);
      // The HUD's scenes take input too but have nothing to point at: the mouse
      // stays the camera's.
      Collect(base, f, scene, menu.widgets, 0);
      if (menu.render_target)
      {
        // Laid out in the texture it is drawn into, if its widgets fit there.
        const float width = float(LoadU32(base, menu.render_target + uint32_t(f.target_x)));
        const float height = float(LoadU32(base, menu.render_target + uint32_t(f.target_y)));
        float right = 0.0f, bottom = 0.0f;
        for (const Widget &w : menu.widgets)
        {
          right = std::fmax(right, w.x1 - (w.kind == Kind::kValue ? kValueArrows : 0.0f));
          bottom = std::fmax(bottom, w.y1);
        }
        if (width > 0.0f && height > 0.0f && right <= width * kFits && bottom <= height * kFits)
        {
          menu.width = width;
          menu.height = height;
        }
      }
      return !menu.widgets.empty();
    }
    return false;
  }

  // The smallest one hit (a list's item, not the list), else the nearest.
  const Widget *Hit(const Menu &menu, float x, float y, float reach)
  {
    const Widget *hit = nullptr;
    float hit_area = 0.0f, nearest = reach;
    for (const Widget &w : menu.widgets)
    {
      const float rx = x - w.x0 - w.shift_x, ry = y - w.y0 - w.shift_y;
      const float lx = rx * w.inverse[0] + ry * w.inverse[2];
      const float ly = rx * w.inverse[1] + ry * w.inverse[3];
      const float dx = std::fmax(std::fmax(-lx, 0.0f), lx - (w.x1 - w.x0));
      const float dy = std::fmax(std::fmax(-ly, 0.0f), ly - (w.y1 - w.y0));
      const float area = (w.x1 - w.x0) * (w.y1 - w.y0);
      const float distance = std::hypot(dx, dy);
      if (distance == 0.0f ? (!hit || nearest > 0.0f || area < hit_area) : distance < nearest)
      {
        hit = &w;
        hit_area = area;
        nearest = distance;
      }
    }
    return hit;
  }

  uint32_t NavigationTarget(const uint8_t *base, uint32_t widget, int face)
  {
    const Layout &f = Fields(base);
    return f.Found() ? LoadU32(base, widget + uint32_t(f.navigation + f.navigation_target + face * 4)) : 0;
  }

  bool IsFocused(const uint8_t *base, uint32_t widget)
  {
    static uint32_t focused = 0;
    const Layout &f = Fields(base);
    return f.Found() && InState(base, f, widget, Class(base, focused, "UIState_Focused"));
  }

  void Focus(PPCContext &ctx, uint8_t *base, uint32_t widget)
  {
    const uint32_t player = call::Function(ctx, base, kBestPlayerIndex, {widget});
    call::Virtual(ctx, base, widget, kSetFocus, {0, player});
  }
} // namespace ao2::ui::menu
