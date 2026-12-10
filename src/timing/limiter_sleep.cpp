#include <rex/cvar.h>
#include <rex/hook.h>

#include "common/memory.h"
#include "timing/fps_limiter.h"
#include "timing/precise_sleeper.h"

REXCVAR_DEFINE_BOOL(ao2_limiter_sleep, true, "Gameplay",
                    "The frame limiter of ao2_fps_unlock sleeps until the frame's time instead of "
                    "spinning on a core")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_INT32(ao2_limiter_spin_us, 600, "Gameplay",
                     "ao2_limiter_sleep: microseconds before the frame's time left to the game's "
                     "own loop at least (more when the timer wakes later than that)")
    .range(0, 5000)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REX_EXTERN(__imp__sub_829C8978);

namespace
{
  constexpr uint32_t kLastFrameSeconds = 0x83115760; // double
  constexpr uint32_t kNowSeconds = 0x830E6E08;       // double
  // Return addresses of the limiter's two appSleep calls in sub_8247D450.
  constexpr uint32_t kAfterLongSleep = 0x8247D588;
  constexpr uint32_t kAfterYield = 0x8247D5C0;
  // A longer wait is not this frame's (a hitch, a clock jump): left to the game.
  constexpr double kMaxWaitSeconds = 0.1;

  thread_local ao2::timing::PreciseSleeper t_sleeper;

  // true when the wait was done here and the game's sleep is skipped.
  bool LimiterSleep(PPCContext &ctx, const uint8_t *base)
  {
    const uint32_t lr = uint32_t(ctx.lr);
    if ((lr != kAfterYield && lr != kAfterLongSleep) || !ao2::timing::FpsUnlocked() ||
        !REXCVAR_GET(ao2_limiter_sleep))
    {
      return false;
    }
    const double remaining = ao2::mem::LoadF64(base, kLastFrameSeconds) +
                             1.0 / double(ao2::timing::FpsTarget()) -
                             ao2::mem::LoadF64(base, kNowSeconds);
    const double spin = double(REXCVAR_GET(ao2_limiter_spin_us)) * 1e-6;
    if (!(remaining > spin) || remaining > kMaxWaitSeconds)
    {
      // The game's whole-millisecond sleep would overshoot the little left.
      return lr == kAfterLongSleep && remaining <= spin;
    }
    t_sleeper.Sleep(remaining, spin);
    return true;
  }
} // namespace

// appSleep(f1 = seconds).
REX_HOOK_RAW(sub_829C8978)
{
  if (!LimiterSleep(ctx, base))
  {
    __imp__sub_829C8978(ctx, base);
  }
}
