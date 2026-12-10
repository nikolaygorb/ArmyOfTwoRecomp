#include "timing/fps_limiter.h"

#include <algorithm>

#include <rex/ppc/context.h>

#include "game_cvars.h"

namespace
{
  constexpr int32_t kMinFps = 30; // the console's own rate
  constexpr int32_t kMaxFps = 1000;
  constexpr uint64_t kPresentImmediately = 0; // the limiter does the pacing
} // namespace

namespace ao2::timing
{
  bool FpsUnlocked()
  {
    return REXCVAR_GET(ao2_fps_unlock) > 0;
  }

  int32_t FpsTarget()
  {
    return std::clamp(REXCVAR_GET(ao2_fps_unlock), kMinFps, kMaxFps);
  }
} // namespace ao2::timing

void Ao2FpsUnlockLimiterHook(PPCRegister &f0, PPCRegister &f1)
{
  if (!ao2::timing::FpsUnlocked() || !(f1.f64 > 0.0))
  {
    return;
  }
  f0.f64 = f1.f64 / double(ao2::timing::FpsTarget());
}

// The game asks for every other vblank (30 FPS).
bool Ao2FpsUnlockIntervalHook(PPCRegister &r10)
{
  if (!ao2::timing::FpsUnlocked())
  {
    return false;
  }
  r10.u64 = kPresentImmediately;
  return true;
}
