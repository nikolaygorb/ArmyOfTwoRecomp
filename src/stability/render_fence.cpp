#include <rex/hook.h>

REX_EXTERN(__imp__sub_82534288);
REX_EXTERN(__imp__sub_82458068);

namespace
{
  constexpr int32_t kInfinite = -1;
  constexpr uint32_t kRecheckMs = 1;
  thread_local bool t_in_fence_wait = false;
} // namespace

// FRenderCommandFence::Wait (r3 = fence, r4 = count).
REX_HOOK_RAW(sub_82534288)
{
  t_in_fence_wait = true;
  __imp__sub_82534288(ctx, base);
  t_in_fence_wait = false;
}

// FEvent::Wait (r3 = event, r4 = milliseconds), event vtable +20.
REX_HOOK_RAW(sub_82458068)
{
  if (t_in_fence_wait && ctx.r4.s32 == kInfinite)
  {
    ctx.r4.u64 = kRecheckMs;
  }
  __imp__sub_82458068(ctx, base);
}
