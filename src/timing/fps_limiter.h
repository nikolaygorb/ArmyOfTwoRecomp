#pragma once

#include <cstdint>

namespace ao2::timing
{
  bool FpsUnlocked();
  // The cap while unlocked (ao2_fps_unlock, 30-1000). Never unlimited: the
  // limiter's wait is 1 / cap.
  int32_t FpsTarget();
} // namespace ao2::timing
