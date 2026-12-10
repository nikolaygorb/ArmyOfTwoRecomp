#include <rex/cvar.h>
#include <rex/hook.h>

#include "common/cpu_pause.h"

REXCVAR_DEFINE_BOOL(ao2_occlusion_no_wait, true, "GPU",
                    "Occlusion results not ready yet count as visible instead of the rendering "
                    "thread waiting for them (the GPU no longer runs out of work)")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REX_EXTERN(__imp__sub_829D49E0);

namespace
{
  constexpr uint32_t kAfterTimedRead = 0x82553F78; // sub_82553ED0's call
  constexpr int kPauseSpins = 64;
} // namespace

// EA's occlusion result read (r3 = query, r4 = result, r5 = wait) -> r3 = 1
// when the result is there.
REX_HOOK_RAW(sub_829D49E0)
{
  if (!REXCVAR_GET(ao2_occlusion_no_wait) || !ctx.r5.u32)
  {
    __imp__sub_829D49E0(ctx, base);
    return;
  }
  if (uint32_t(ctx.lr) != kAfterTimedRead)
  {
    ctx.r5.u64 = 0;
    __imp__sub_829D49E0(ctx, base);
    return;
  }
  const uint64_t query = ctx.r3.u64;
  const uint64_t result = ctx.r4.u64;
  const uint64_t lr = ctx.lr;
  for (;;)
  {
    ctx.r3.u64 = query;
    ctx.r4.u64 = result;
    ctx.r5.u64 = 0;
    __imp__sub_829D49E0(ctx, base);
    ctx.lr = lr;
    if (ctx.r3.u32)
    {
      return;
    }
    ao2::CpuPause(kPauseSpins);
  }
}
