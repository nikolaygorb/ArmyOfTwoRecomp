#pragma once

#include <chrono>
#include <cstdint>
#include <deque>

namespace ao2::ui::menu
{
  // Buttons pressed for the menus one after another, each held and let go as
  // long as a finger does: a menu misses a press of a frame or two.
  class PadPresses
  {
  public:
    void Press(uint16_t buttons)
    {
      if (queue_.size() < kMaxQueued)
      {
        queue_.push_back(buttons);
      }
    }

    bool Empty() const { return queue_.empty(); }

    void Clear()
    {
      queue_.clear();
      since_ = {};
    }

    // The buttons held now (0 while letting go).
    uint16_t Next()
    {
      if (queue_.empty())
      {
        return 0;
      }
      const auto now = Clock::now();
      if (since_ == Clock::time_point{})
      {
        since_ = now;
      }
      if (now - since_ < kHold)
      {
        return queue_.front();
      }
      if (now - since_ >= kHold + kRelease)
      {
        queue_.pop_front();
        since_ = {};
      }
      return 0;
    }

  private:
    using Clock = std::chrono::steady_clock;
    static constexpr auto kHold = std::chrono::milliseconds(60);
    static constexpr auto kRelease = std::chrono::milliseconds(60);
    static constexpr size_t kMaxQueued = 16;

    std::deque<uint16_t> queue_;
    Clock::time_point since_{};
  };
} // namespace ao2::ui::menu
