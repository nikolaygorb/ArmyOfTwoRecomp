#pragma once

#include <cstdint>

#include "common/memory.h"

namespace ao2::frame_sync
{
  constexpr uint32_t kObject = 0x831228C8; // FrameSync*
  constexpr uint32_t kMode = 16;
  // Single player and split-screen run the frame sync too (mode 4, the
  // player's own input replayed): only mode 1 is a network game.
  constexpr uint32_t kModeOnline = 1;

  inline bool IsOnline(const uint8_t *base, uint32_t sync)
  {
    return sync && mem::LoadU32(base, sync + kMode) == kModeOnline;
  }

  inline bool InNetworkGame(const uint8_t *base)
  {
    return IsOnline(base, mem::LoadU32(base, kObject));
  }
} // namespace ao2::frame_sync
