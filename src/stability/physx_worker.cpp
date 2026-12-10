#include <atomic>
#include <chrono>
#include <thread>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/runtime.h>

#include "common/memory.h"

REX_EXTERN(__imp__sub_827A31A8);

namespace
{
  // Worker (vtable 0x820BB91C, at [0x83121684]).
  constexpr uint32_t kWorkerScene = 4;
  constexpr uint32_t kWorkerStep = 8;  // float
  constexpr uint32_t kWorkerStart = 12; // FEvent*, auto-reset
  constexpr uint32_t kWorkerDone = 16;  // FEvent*, manual reset
  // FEvent and NxScene vtable slots.
  constexpr uint32_t kTrigger = 8, kReset = 12, kWait = 20, kSimulate = 380;
  // A worker that is gone would hang the kick's own wait anyway.
  constexpr auto kMaxKickWait = std::chrono::seconds(2);

  std::atomic<uint64_t> g_kicks{0};
  std::atomic<uint64_t> g_taken{0};
  std::atomic<uint32_t> g_waited{0};

  // The worker's own thread: no context to restore.
  void CallVirtual(PPCContext &ctx, uint8_t *base, uint32_t object, uint32_t slot)
  {
    ctx.r3.u64 = object;
    const uint32_t function = ao2::mem::LoadU32(base, ao2::mem::LoadU32(base, object) + slot);
    rex::runtime::ResolveIndirectFunction(function)(ctx, base);
  }

  void WaitUntilPreviousKickTaken()
  {
    if (g_taken.load(std::memory_order_acquire) >= g_kicks.load(std::memory_order_relaxed))
    {
      return;
    }
    const auto start = std::chrono::steady_clock::now();
    while (g_taken.load(std::memory_order_acquire) < g_kicks.load(std::memory_order_relaxed) &&
           std::chrono::steady_clock::now() - start < kMaxKickWait)
    {
      std::this_thread::yield();
    }
    const uint32_t waited = g_waited.fetch_add(1, std::memory_order_relaxed) + 1;
    if ((waited & (waited - 1)) == 0)
    {
      REXLOG_INFO("physx worker: a kick waited for the worker to take the previous one ({} times)",
                  waited);
    }
  }
} // namespace

// The worker's Run: the game's loop, counting each kick it has taken.
REX_HOOK_RAW(sub_827BF198)
{
  const uint32_t self = ctx.r3.u32;
  for (;;)
  {
    ctx.r4.s64 = -1; // INFINITE
    CallVirtual(ctx, base, ao2::mem::LoadU32(base, self + kWorkerStart), kWait);
    CallVirtual(ctx, base, ao2::mem::LoadU32(base, self + kWorkerDone), kReset);
    const uint32_t scene = ao2::mem::LoadU32(base, self + kWorkerScene);
    const float step = ao2::mem::LoadF32(base, self + kWorkerStep);
    g_taken.fetch_add(1, std::memory_order_release);
    ctx.f1.f64 = step;
    CallVirtual(ctx, base, scene, kSimulate);
    CallVirtual(ctx, base, ao2::mem::LoadU32(base, self + kWorkerDone), kTrigger);
  }
}

// The kick (scene, DeltaTime, MaxSubstep, MaxSubsteps, ...).
REX_HOOK_RAW(sub_827A31A8)
{
  WaitUntilPreviousKickTaken();
  __imp__sub_827A31A8(ctx, base);
  g_kicks.fetch_add(1, std::memory_order_release);
}
