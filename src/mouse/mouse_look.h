#pragma once

#include <rex/ui/window.h>
#include <rex/ui/window_listener.h>

#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>

namespace rex::ui
{
  class ImGuiDrawer;
  class WindowedAppContext;
} // namespace rex::ui

namespace ao2::mouse
{

  // Degrees, after ao2_mouse_sensitivity and the ao2_mouse_invert_* cvars.
  struct Turn
  {
    double yaw;   // + = turn right
    double pitch; // + = mouse moved down (pointer y grows downward)
  };

  class MouseLook final : public rex::ui::WindowInputListener, public rex::ui::WindowListener
  {
  public:
    static MouseLook &Get();

    MouseLook(const MouseLook &) = delete;
    MouseLook &operator=(const MouseLook &) = delete;

    // Call once, after the main window has opened. imgui is optional: when
    // given, the mouse is handed back while an overlay wants it. overlay_open:
    // an overlay is open that the locked pointer could never reach.
    void Attach(rex::ui::Window *window, rex::ui::ImGuiDrawer *imgui = nullptr,
                std::function<bool()> overlay_open = {});

    // ao2_mouse_look is on. Cheap; lets a hook skip its own work.
    bool Enabled() const;

    // Called by a look hook once per look update (guest thread). Drives the
    // hand-over from mnk and returns the mouse turn since the last call, or
    // nullopt while the pointer is not ours yet. extra_scale multiplies the
    // turn (zoom).
    std::optional<Turn> Consume(double extra_scale);

    // The menus' cursor (menu_pointer.cpp), while a menu polls it: the pointer
    // is free and mnk leaves the mouse alone. False when it can't be the menus'
    // (no focus, an overlay has it). It lapses shortly after the last call.
    bool RefreshMenuPointer();
    void ReleaseMenuPointer();

    // rex::ui::WindowInputListener
    void OnMouseMove(rex::ui::MouseEvent &e) override;

    // rex::ui::WindowListener
    void OnLostFocus(rex::ui::UISetupEvent &) override;
    void OnGotFocus(rex::ui::UISetupEvent &) override;
    void OnClosing(rex::ui::UIEvent &) override;
    // An in-game quit destroys the window without closing it.
    void OnDestroying(rex::ui::UIEvent &e) override { OnClosing(e); }

  private:
    MouseLook() = default;
    ~MouseLook();

    enum class Phase
    {
      kIdle,      // mnk owns the mouse
      kHandoff,   // mnk told to let go, waiting for it to do so
      kEngaging,  // capture request posted to the UI thread
      kEngaged,   // pointer locked, deltas flowing
      kReleasing, // release request posted to the UI thread
    };

    using Clock = std::chrono::steady_clock;
    using UiTask = std::function<void()>;

    UiTask BeginReleaseLocked();
    UiTask BeginEngageLocked();
    Turn TakeTurnLocked(double extra_scale);
    bool OverlayWantsMouse() const;
    // mnk maps the mouse to the stick and captures it only while neither the
    // look nor a menu has it.
    void SetMnkMouseLocked();

    // Call without mu_ held.
    void Post(UiTask task);

    void WatchdogLoop();

    rex::ui::Window *window_ = nullptr;
    rex::ui::WindowedAppContext *ui_ = nullptr;
    rex::ui::ImGuiDrawer *imgui_ = nullptr;
    std::function<bool()> overlay_open_;

    mutable std::mutex mu_;
    Phase phase_ = Phase::kIdle;
    bool has_focus_ = true;
    // Set by the UI-thread engage task
    bool captured_ = false;
    rex::ui::Window::CursorVisibility saved_cursor_ = rex::ui::Window::CursorVisibility::kVisible;
    Clock::time_point handoff_since_{};
    Clock::time_point last_consume_{};
    Clock::time_point menu_pointer_until_{};

    double pending_dx_ = 0.0;
    double pending_dy_ = 0.0;

    std::thread watchdog_;
    std::condition_variable watchdog_cv_;
    bool watchdog_stop_ = false;
  };

} // namespace ao2::mouse
