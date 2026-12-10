#include <chrono>
#include <thread>

#include <rex/cvar.h>
#include <rex/hook.h>

#include "common/pad_poll.h"

REXCVAR_DEFINE_BOOL(ao2_pad_poll_main_thread_only, true, "Gameplay",
                    "Only the game's main thread sends pad input to the engine (the movie and "
                    "loading threads' polls crashed now and then)");

REX_EXTERN(__imp__sub_829C93D8);

namespace
{
  constexpr auto kOtherThreadPoll = std::chrono::milliseconds(1);
} // namespace

// The viewport's ProcessInput (r3 = viewport, f1 = delta time).
REX_HOOK_RAW(sub_829C93D8)
{
  if (ao2::pad_poll::IsMainThread())
  {
    ao2::pad_poll::RunMainThread(ctx, base);
    __imp__sub_829C93D8(ctx, base);
    return;
  }
  ao2::pad_poll::RunOtherThreads(ctx, base);
  if (!REXCVAR_GET(ao2_pad_poll_main_thread_only))
  {
    __imp__sub_829C93D8(ctx, base);
    return;
  }
  std::this_thread::sleep_for(kOtherThreadPoll);
}
