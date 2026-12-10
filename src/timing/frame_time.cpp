#include <algorithm>

#include <rex/cvar.h>
#include <rex/hook.h>

#include "common/frame_sync.h"
#include "common/memory.h"

REXCVAR_DEFINE_BOOL(ao2_frame_time_fix, true, "Gameplay",
                    "Step the simulation by the real frame time instead of the game's average "
                    "made for 30 FPS (game speed no longer follows the frame rate). Single "
                    "player and split-screen only; network games keep the game's own step")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REX_EXTERN(__imp__sub_82964AC8);

namespace
{
  // A load or a hitch must not throw the simulation forward.
  constexpr double kMaxDeltaSeconds = 0.1;
} // namespace

// Frame sync tick (r3 = sync object, r4 = &GDeltaTime).
REX_HOOK_RAW(sub_82964AC8)
{
  const uint32_t self = ctx.r3.u32;
  const uint32_t delta = ctx.r4.u32;
  const bool fix =
      REXCVAR_GET(ao2_frame_time_fix) && delta && !ao2::frame_sync::IsOnline(base, self);
  const double measured = fix ? ao2::mem::LoadF64(base, delta) : 0.0;

  __imp__sub_82964AC8(ctx, base);

  if (fix && measured > 0.0)
  {
    ao2::mem::StoreF64(base, delta, std::min(measured, kMaxDeltaSeconds));
  }
}
