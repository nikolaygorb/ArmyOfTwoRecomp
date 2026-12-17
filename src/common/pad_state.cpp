#include "common/pad_state.h"

#include <cstring>
#include <vector>

#include <rex/hook.h>

REX_EXTERN(__imp__sub_82A3AD70);

namespace ao2::pad_state
{
  namespace
  {
    constexpr uint32_t kStateSize = 16;

    std::vector<Filter> &Filters()
    {
      static std::vector<Filter> filters;
      return filters;
    }
  } // namespace

  Registration::Registration(Filter filter)
  {
    Filters().push_back(filter);
  }

  uint16_t Buttons(const uint8_t *base, uint32_t state)
  {
    return uint16_t(base[state + kButtons] << 8 | base[state + kButtons + 1]);
  }

  void SetButtons(PPCContext &ctx, uint8_t *base, uint32_t state, uint16_t buttons)
  {
    if (ctx.r3.u32 != 0)
    {
      std::memset(base + state, 0, kStateSize);
      ctx.r3.u64 = 0;
    }
    base[state + kButtons] = uint8_t(buttons >> 8);
    base[state + kButtons + 1] = uint8_t(buttons);
  }
} // namespace ao2::pad_state

// XInputGetState(r3 = user, r4 = XINPUT_STATE*).
REX_HOOK_RAW(sub_82A3AD70)
{
  const uint32_t user = ctx.r3.u32;
  const uint32_t state = ctx.r4.u32;
  __imp__sub_82A3AD70(ctx, base);
  if (!state || user >= ao2::pad_state::kMaxUsers)
  {
    return;
  }
  for (const ao2::pad_state::Filter filter : ao2::pad_state::Filters())
  {
    filter(ctx, base, user, state);
  }
}
