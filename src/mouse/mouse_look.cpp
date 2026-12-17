// mouse_look.cpp - see mouse_look.h.
#include "mouse_look.h"

#include <imgui.h>

#include <rex/cvar.h>
#include <rex/input/mnk/mnk_input_driver.h>
#include <rex/logging.h>
#include <rex/ui/imgui_drawer.h>
#include <rex/ui/windowed_app_context.h>

#include <algorithm>
#include <cmath>

REXCVAR_DEFINE_BOOL(ao2_mouse_look, true, "Mouse",
                    "Native mouse look: mouse motion turns the camera directly (1:1, no dead "
                    "zone, response curve or acceleration) instead of emulating the right stick. "
                    "Where the look hooks do not run (menus, driving a vehicle) the stick "
                    "emulation stays in charge. Needs mnk_mode and mnk_mouse")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_DOUBLE(ao2_mouse_sensitivity, 2.0, "Mouse",
                      "Mouse look sensitivity: camera turn per mouse count = 0.022 deg x this "
                      "(as in Source games)")
    .range(0.01, 100.0)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_BOOL(ao2_mouse_invert_x, false, "Mouse", "Invert the horizontal mouse look axis")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_BOOL(ao2_mouse_invert_y, false, "Mouse",
                    "Invert the vertical mouse look axis (on top of the in-game Invert Y option)")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

namespace ao2::mouse
{

  namespace
  {
    // If Consume() stops being called (the look hooks don't run in this game
    // state: menu, cutscene, vehicle...) the pointer must not stay hidden and
    // locked with nothing consuming its motion.
    constexpr std::chrono::milliseconds kConsumerTimeout{300};
    constexpr std::chrono::milliseconds kWatchdogPeriod{100};
    // A menu polls its cursor every frame; this long after the last poll it is gone.
    constexpr std::chrono::milliseconds kMenuPointerTimeout{300};

    // After asking mnk to let go: never engage before the short one (a capture
    // update may already be queued on its side), and stop waiting for it to
    // release after the long one.
    constexpr std::chrono::milliseconds kHandoffMin{50};
    constexpr std::chrono::milliseconds kHandoffMax{300};

    constexpr double kDegreesPerCount = 0.022;

    // Guards against a stalled frame or a pointer teleport turning into one
    // huge snap: no single Consume() turns the camera by more than this.
    constexpr double kMaxDegreesPerCall = 90.0;
  } // namespace

  MouseLook &MouseLook::Get()
  {
    static MouseLook instance;
    return instance;
  }

  MouseLook::~MouseLook()
  {
    {
      std::lock_guard lock(mu_);
      watchdog_stop_ = true;
    }
    watchdog_cv_.notify_all();
    if (watchdog_.joinable())
    {
      watchdog_.join();
    }
  }

  void MouseLook::Attach(rex::ui::Window *window, rex::ui::ImGuiDrawer *imgui,
                         std::function<bool()> overlay_open)
  {
    if (!window)
    {
      return;
    }
    {
      std::lock_guard lock(mu_);
      if (window_)
      {
        return; // already attached
      }
      window_ = window;
      ui_ = &window->app_context();
      imgui_ = imgui;
      overlay_open_ = std::move(overlay_open);
      // Assumed focused until told otherwise, like the mnk driver does: the
      // window may not report its state yet and a focus event may never come.
      has_focus_ = true;
    }
    window->AddInputListener(this, 0);
    window->AddListener(this);
    watchdog_ = std::thread([this] { WatchdogLoop(); });
  }

  bool MouseLook::Enabled() const
  {
    return REXCVAR_GET(ao2_mouse_look);
  }

  bool MouseLook::RefreshMenuPointer()
  {
    UiTask task;
    {
      std::lock_guard lock(mu_);
      if (!window_ || !has_focus_ || OverlayWantsMouse())
      {
        if (menu_pointer_until_ != Clock::time_point{})
        {
          menu_pointer_until_ = {};
          SetMnkMouseLocked();
        }
        return false;
      }
      menu_pointer_until_ = Clock::now() + kMenuPointerTimeout;
      task = BeginReleaseLocked();
      SetMnkMouseLocked();
    }
    Post(std::move(task));
    return true;
  }

  void MouseLook::ReleaseMenuPointer()
  {
    std::lock_guard lock(mu_);
    if (menu_pointer_until_ == Clock::time_point{})
    {
      return;
    }
    menu_pointer_until_ = {};
    SetMnkMouseLocked();
  }

  void MouseLook::SetMnkMouseLocked()
  {
    rex::input::mnk::SetMouseLookActive(phase_ == Phase::kIdle &&
                                        menu_pointer_until_ == Clock::time_point{});
  }

  void MouseLook::OnMouseMove(rex::ui::MouseEvent &e)
  {
    std::lock_guard lock(mu_);
    if (phase_ != Phase::kEngaged)
    {
      return;
    }
    pending_dx_ += e.dx();
    pending_dy_ += e.dy();
  }

  void MouseLook::OnLostFocus(rex::ui::UISetupEvent &)
  {
    UiTask task;
    {
      std::lock_guard lock(mu_);
      has_focus_ = false;
      task = BeginReleaseLocked();
    }
    Post(std::move(task));
  }

  void MouseLook::OnGotFocus(rex::ui::UISetupEvent &)
  {
    std::lock_guard lock(mu_);
    has_focus_ = true;
  }

  void MouseLook::OnClosing(rex::ui::UIEvent &)
  {
    {
      // The window is going away with its capture; nothing to undo on it, only
      // the mnk driver to hand the mouse back to.
      std::lock_guard lock(mu_);
      phase_ = Phase::kIdle;
      menu_pointer_until_ = {};
      captured_ = false;
      window_ = nullptr;
      ui_ = nullptr;
      watchdog_stop_ = true;
      SetMnkMouseLocked();
    }
    watchdog_cv_.notify_all();
  }

  bool MouseLook::OverlayWantsMouse() const
  {
    return (overlay_open_ && overlay_open_()) || (imgui_ && imgui_->GetIO().WantCaptureMouse);
  }

  MouseLook::UiTask MouseLook::BeginEngageLocked()
  {
    phase_ = Phase::kEngaging;
    return [this]
    {
      rex::ui::Window *window = nullptr;
      {
        std::lock_guard lock(mu_);
        if (phase_ != Phase::kEngaging)
        {
          return; // released again before this ran
        }
        window = window_;
      }
      if (!window)
      {
        return;
      }

      // Window state is touched on the UI thread only, and outside the lock.
      const auto visibility = window->GetCursorVisibility();
      const auto restore_to = visibility == rex::ui::Window::CursorVisibility::kHidden
                                  ? rex::ui::Window::CursorVisibility::kVisible
                                  : visibility;
      window->SetCursorVisibility(rex::ui::Window::CursorVisibility::kHidden);
      window->CaptureMouse();
      if (!window->SetRelativeMouseMode(true))
      {
        REXLOG_WARN("ao2_mouse_look: this window backend has no pointer lock, mouse motion is "
                    "taken from raw pointer deltas without re-centering");
      }

      std::lock_guard lock(mu_);
      captured_ = true;
      saved_cursor_ = restore_to;
      pending_dx_ = pending_dy_ = 0.0;
      // A release posted meanwhile keeps its phase and undoes the capture.
      if (phase_ == Phase::kEngaging)
      {
        phase_ = Phase::kEngaged;
      }
    };
  }

  MouseLook::UiTask MouseLook::BeginReleaseLocked()
  {
    if (phase_ == Phase::kIdle || phase_ == Phase::kReleasing)
    {
      return {};
    }
    phase_ = Phase::kReleasing;
    return [this]
    {
      rex::ui::Window *window = nullptr;
      bool captured = false;
      auto restore_to = rex::ui::Window::CursorVisibility::kVisible;
      {
        std::lock_guard lock(mu_);
        window = window_;
        captured = captured_;
        restore_to = saved_cursor_;
      }
      if (captured && window)
      {
        window->SetRelativeMouseMode(false);
        window->ReleaseMouse();
        window->SetCursorVisibility(restore_to);
      }
      std::lock_guard lock(mu_);
      captured_ = false;
      pending_dx_ = pending_dy_ = 0.0;
      phase_ = Phase::kIdle;
      // Only now: mnk re-captures on its next poll, after the pointer is free
      // (unless a menu has the cursor).
      SetMnkMouseLocked();
    };
  }

  void MouseLook::Post(UiTask task)
  {
    if (!task)
    {
      return;
    }
    rex::ui::WindowedAppContext *ui;
    {
      std::lock_guard lock(mu_);
      ui = ui_;
    }
    if (ui && ui->CallInUIThreadDeferred(std::move(task)))
    {
      return;
    }
    // No UI thread to run it on (shutting down): there is no window state left
    // worth undoing, just give the mouse back to mnk.
    std::lock_guard lock(mu_);
    phase_ = Phase::kIdle;
    menu_pointer_until_ = {};
    captured_ = false;
    SetMnkMouseLocked();
  }

  void MouseLook::WatchdogLoop()
  {
    std::unique_lock lock(mu_);
    while (!watchdog_stop_)
    {
      watchdog_cv_.wait_for(lock, kWatchdogPeriod);
      if (watchdog_stop_)
      {
        break;
      }
      if (menu_pointer_until_ != Clock::time_point{} && Clock::now() >= menu_pointer_until_)
      {
        menu_pointer_until_ = {};
        SetMnkMouseLocked();
      }
      if (phase_ != Phase::kIdle && phase_ != Phase::kReleasing &&
          Clock::now() - last_consume_ > kConsumerTimeout)
      {
        UiTask task = BeginReleaseLocked();
        lock.unlock();
        Post(std::move(task));
        lock.lock();
      }
    }
  }

  std::optional<Turn> MouseLook::Consume(double extra_scale)
  {
    UiTask task;
    std::optional<Turn> result;
    {
      std::lock_guard lock(mu_);
      const auto now = Clock::now();
      last_consume_ = now;

      const bool want = REXCVAR_GET(ao2_mouse_look) && window_ && has_focus_ &&
                        menu_pointer_until_ == Clock::time_point{} && !OverlayWantsMouse();
      if (!want)
      {
        task = BeginReleaseLocked();
      }
      else
      {
        switch (phase_)
        {
        case Phase::kIdle:
          // Claim: mnk stops mapping the mouse to the stick and releases its
          // own capture on its next poll.
          rex::input::mnk::SetMouseLookActive(false);
          phase_ = Phase::kHandoff;
          handoff_since_ = now;
          break;

        case Phase::kHandoff:
        {
          const auto waited = now - handoff_since_;
          const bool mnk_let_go =
              window_->GetCursorVisibility() != rex::ui::Window::CursorVisibility::kHidden;
          if (waited >= kHandoffMin && (mnk_let_go || waited >= kHandoffMax))
          {
            task = BeginEngageLocked();
          }
          break;
        }

        case Phase::kEngaging:
        case Phase::kReleasing:
          break;

        case Phase::kEngaged:
          result = TakeTurnLocked(extra_scale);
          break;
        }
      }
    }
    Post(std::move(task));
    return result;
  }

  Turn MouseLook::TakeTurnLocked(double extra_scale)
  {
    const double dx = pending_dx_;
    const double dy = pending_dy_;
    pending_dx_ = pending_dy_ = 0.0;

    const double degrees_per_count =
        REXCVAR_GET(ao2_mouse_sensitivity) * kDegreesPerCount * extra_scale;
    const double x_sign = REXCVAR_GET(ao2_mouse_invert_x) ? -1.0 : 1.0;
    const double y_sign = REXCVAR_GET(ao2_mouse_invert_y) ? -1.0 : 1.0;

    const double yaw = dx * degrees_per_count * x_sign;
    const double pitch = dy * degrees_per_count * y_sign;
    if (!std::isfinite(yaw) || !std::isfinite(pitch))
    {
      return Turn{0.0, 0.0};
    }
    return Turn{std::clamp(yaw, -kMaxDegreesPerCall, kMaxDegreesPerCall),
                std::clamp(pitch, -kMaxDegreesPerCall, kMaxDegreesPerCall)};
  }

} // namespace ao2::mouse
