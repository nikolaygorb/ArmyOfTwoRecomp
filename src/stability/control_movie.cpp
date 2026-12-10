#include <rex/hook.h>
#include <rex/logging.h>

#include "common/memory.h"

REX_EXTERN(__imp__sub_822B4B08);
REX_EXTERN(__imp__sub_822B4B28);

namespace
{
  using ao2::mem::LoadU32;
  using ao2::mem::StoreU32;

  constexpr uint32_t kInputLinks = 136;     // SequenceOp.InputLinks (TArray)
  constexpr uint32_t kInputLinkSize = 40;   // FSeqOpInputLink
  constexpr uint32_t kImpulseWord = 12;     // its bHasImpulse word
  constexpr uint32_t kHasImpulse = 0x80000000;

  void ActivatedAsStop(PPCContext &ctx, uint8_t *base, void (*original)(PPCContext &, uint8_t *))
  {
    const uint32_t op = ctx.r3.u32;
    const uint32_t links = LoadU32(base, op + kInputLinks);
    const uint32_t count = LoadU32(base, op + kInputLinks + 4);
    const uint32_t play_word = links + kImpulseWord;
    const uint32_t stop_word = links + kInputLinkSize + kImpulseWord;
    const uint32_t play = links && count >= 2 ? LoadU32(base, play_word) : 0;
    const bool both = (play & kHasImpulse) && (LoadU32(base, stop_word) & kHasImpulse);
    if (!both)
    {
      original(ctx, base);
      return;
    }
    REXLOG_INFO("ControlMovie {:08X}: Play and Stop in one update, run as Stop", op);
    StoreU32(base, play_word, play & ~kHasImpulse);
    original(ctx, base);
    StoreU32(base, play_word, play);
  }
} // namespace

// The two ControlMovie ops' Activated (Kismet and UI action): InputLinks[0]
// is passed on as "play".
REX_HOOK_RAW(sub_822B4B08)
{
  ActivatedAsStop(ctx, base, __imp__sub_822B4B08);
}

REX_HOOK_RAW(sub_822B4B28)
{
  ActivatedAsStop(ctx, base, __imp__sub_822B4B28);
}
