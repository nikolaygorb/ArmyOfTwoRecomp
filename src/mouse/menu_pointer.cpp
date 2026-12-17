#include "mouse/menu_pointer.h"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <utility>

#include <rex/cvar.h>
#include <rex/ui/display_aspect.h>
#include <rex/ui/window.h>
#include <rex/ui/window_listener.h>

#include "mouse/mouse_look.h"

REXCVAR_DEFINE_BOOL(ao2_menu_mouse, true, "Mouse",
                    "Mouse in the menus: pointing focuses, the left button selects, the right "
                    "one goes back, the wheel moves up / down")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

namespace ao2::mouse
{
  namespace
  {
    using Button = rex::ui::MouseEvent::Button;
    using Clock = std::chrono::steady_clock;

    // Events this long after the last poll belong to no menu.
    constexpr auto kPollLifetime = std::chrono::milliseconds(300);
    // Above mnk (0) and mouse look (0): their fire / aim binds don't see clicks in menus.
    // Below the key capture of the bindings (1024).
    constexpr int kListenerPriority = 512;
    constexpr int kMaxWheelSteps = 8;

    constexpr double kMenuWidth = 1280.0;
    constexpr double kMenuHeight = 720.0;

    class Pointer final : public rex::ui::WindowInputListener, public rex::ui::WindowListener
    {
    public:
      std::mutex mutex;
      rex::ui::Window *window = nullptr;
      MenuPointerInput input;
      Clock::time_point last_poll{};

      void OnMouseMove(rex::ui::MouseEvent &event) override
      {
        std::lock_guard lock(mutex);
        if (Active())
        {
          Place(event);
          input.moved = true;
        }
      }

      void OnMouseDown(rex::ui::MouseEvent &event) override
      {
        std::lock_guard lock(mutex);
        const auto button = event.button();
        if (!Active() || (button != Button::kLeft && button != Button::kRight))
        {
          return;
        }
        Place(event);
        ++(button == Button::kLeft ? input.clicks : input.backs);
        event.set_handled(true);
      }

      void OnMouseUp(rex::ui::MouseEvent &event) override
      {
        std::lock_guard lock(mutex);
        const auto button = event.button();
        if (Active() && (button == Button::kLeft || button == Button::kRight))
        {
          event.set_handled(true);
        }
      }

      void OnMouseWheel(rex::ui::MouseEvent &event) override
      {
        std::lock_guard lock(mutex);
        if (!Active() || !event.scroll_y())
        {
          return;
        }
        const int detents = event.scroll_y() / int(rex::ui::MouseEvent::kScrollPerDetent);
        const int steps = detents ? detents : (event.scroll_y() > 0 ? 1 : -1);
        input.wheel = std::clamp(input.wheel + steps, -kMaxWheelSteps, kMaxWheelSteps);
        event.set_handled(true);
      }

      void OnLostFocus(rex::ui::UISetupEvent &) override
      {
        std::lock_guard lock(mutex);
        Reset();
      }

      void OnDestroying(rex::ui::UIEvent &) override
      {
        std::lock_guard lock(mutex);
        Reset();
        window = nullptr;
      }

      // Call with `mutex` held.
      void Reset()
      {
        input = {};
        last_poll = {};
        MouseLook::Get().ReleaseMenuPointer();
      }

    private:
      bool Active() const
      {
        return window && window->HasFocus() && Clock::now() - last_poll < kPollLifetime;
      }

      // The picture fills the window, or keeps its shape with bars
      // (present_letterbox): 16:9, or the wider shape the cameras draw for
      // (display_aspect), whose 16:9 middle holds the menus (render/aspect).
      void Place(const rex::ui::MouseEvent &event)
      {
        const double width = window->GetActualPhysicalWidth();
        const double height = window->GetActualPhysicalHeight();
        if (width <= 0 || height <= 0)
        {
          return;
        }
        const auto frame = rex::ui::display_aspect::GetTitleFrameAspect();
        const double shape = frame.valid() ? frame.value() : kMenuWidth / kMenuHeight;
        const bool letterbox = rex::cvar::GetFlagByName("present_letterbox") == "true";
        const double image_height = letterbox ? std::min(height, width / shape) : height;
        const double image_width = letterbox ? image_height * shape : width;
        const double menu_width = image_width * std::min(1.0, kMenuWidth / kMenuHeight / shape);
        const double x = (event.x() - (width - menu_width) / 2) * kMenuWidth / menu_width;
        const double y = (event.y() - (height - image_height) / 2) * kMenuHeight / image_height;
        input.inside = x >= 0 && y >= 0 && x < kMenuWidth && y < kMenuHeight;
        input.x = float(x);
        input.y = float(y);
        input.frame_x = float((event.x() - (width - image_width) / 2) / image_width);
        input.frame_y = float((event.y() - (height - image_height) / 2) / image_height);
      }
    } pointer;
  } // namespace

  void AttachMenuPointer(rex::ui::Window *window)
  {
    if (!window)
    {
      return;
    }
    {
      std::lock_guard lock(pointer.mutex);
      pointer.window = window;
    }
    window->AddInputListener(&pointer, kListenerPriority);
    window->AddListener(&pointer);
  }

  void DetachMenuPointer()
  {
    rex::ui::Window *window;
    {
      std::lock_guard lock(pointer.mutex);
      pointer.Reset();
      window = std::exchange(pointer.window, nullptr);
    }
    if (window)
    {
      window->RemoveInputListener(&pointer);
      window->RemoveListener(&pointer);
    }
  }

  std::optional<MenuPointerInput> PollMenuPointer()
  {
    std::lock_guard lock(pointer.mutex);
    if (!pointer.window || !REXCVAR_GET(ao2_menu_mouse) || !MouseLook::Get().RefreshMenuPointer())
    {
      pointer.Reset();
      return std::nullopt;
    }
    pointer.last_poll = Clock::now();
    MenuPointerInput taken = pointer.input;
    pointer.input.moved = false;
    pointer.input.clicks = pointer.input.backs = pointer.input.wheel = 0;
    return taken;
  }

  void ReleaseMenuPointer()
  {
    std::lock_guard lock(pointer.mutex);
    pointer.Reset();
  }
} // namespace ao2::mouse
