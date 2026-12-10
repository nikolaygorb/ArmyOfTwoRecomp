#pragma once

#include <algorithm>
#include <chrono>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace ao2::timing
{
  class PreciseSleeper
  {
  public:
    PreciseSleeper() = default;
    PreciseSleeper(const PreciseSleeper &) = delete;
    PreciseSleeper &operator=(const PreciseSleeper &) = delete;
    ~PreciseSleeper()
    {
#ifdef _WIN32
      if (timer_)
      {
        CloseHandle(timer_);
      }
#endif
    }

    // Sleeps `seconds` minus the margin; nothing when that is not positive.
    void Sleep(double seconds, double min_margin_s)
    {
      if (!InForeground())
      {
        min_margin_s = (std::max)(min_margin_s, kBackgroundMarginS);
      }
      const double margin = std::clamp(late_s_ + kExtraS, min_margin_s, kMaxMarginS);
      const double request = seconds - margin;
      if (request <= 0.0)
      {
        return;
      }
      const auto start = std::chrono::steady_clock::now();
      SleepFor(request);
      const double slept =
          std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
      late_s_ = (std::max)((std::max)(slept - request, 0.0), late_s_ * 0.99);
    }

  private:
#ifdef _WIN32
    // The default timer resolution would wake up to 15 ms late.
    void SleepFor(double seconds)
    {
      if (!timer_)
      {
        timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                        TIMER_ALL_ACCESS);
      }
      LARGE_INTEGER due;
      due.QuadPart = -LONGLONG(seconds * 1e7);
      if (timer_ && due.QuadPart < 0 &&
          SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE))
      {
        WaitForSingleObject(timer_, 100);
      }
    }

    // Looked up every 100 ms: GetForegroundWindow per frame is not free.
    static bool InForeground()
    {
      thread_local ULONGLONG checked = 0;
      thread_local bool foreground = true;
      const ULONGLONG now = GetTickCount64();
      if (now - checked >= 100)
      {
        checked = now;
        DWORD pid = 0;
        HWND window = GetForegroundWindow();
        foreground = window && GetWindowThreadProcessId(window, &pid) &&
                     pid == GetCurrentProcessId();
      }
      return foreground;
    }

    HANDLE timer_ = nullptr;
#else
    static void SleepFor(double seconds)
    {
      std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
    }

    static bool InForeground() { return true; }
#endif

    static constexpr double kExtraS = 0.0002;
    static constexpr double kBackgroundMarginS = 0.003;
    static constexpr double kMaxMarginS = 0.006;
    double late_s_ = 0.0;
  };
} // namespace ao2::timing
