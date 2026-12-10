#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#include <rex/cvar.h>
#include <rex/hook.h>

#include "common/memory.h"

REXCVAR_DEFINE_BOOL(ao2_render_idle_sleep, true, "Gameplay",
                    "The rendering thread sleeps while it has no commands instead of spinning on "
                    "a core")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REX_EXTERN(__imp__sub_822FE4D0);
REX_EXTERN(__imp__sub_8252CDA8);

namespace
{
  constexpr uint32_t kRenderCommandBuffer = 0x83118478; // FRingBuffer
  constexpr uint32_t kWritePointer = 8;
  constexpr uint32_t kReadPointer = 20;
  constexpr auto kMaxSleep = std::chrono::milliseconds(1);
  constexpr uint32_t kCommitPolls = 200;

  std::atomic<uint32_t> g_enqueues{0};
  std::atomic<bool> g_sleeping{false};
  std::mutex g_mutex;
  std::condition_variable g_wake;

  bool Empty(const uint8_t *base)
  {
    return ao2::mem::LoadU32(base, kRenderCommandBuffer + kReadPointer) ==
           ao2::mem::LoadU32(base, kRenderCommandBuffer + kWritePointer);
  }

  void SleepUntilEnqueue(const uint8_t *base)
  {
    const uint32_t seen = g_enqueues.load();
    if (!Empty(base))
    {
      return;
    }
    {
      std::unique_lock lock(g_mutex);
      g_sleeping.store(true);
      if (g_enqueues.load() == seen && Empty(base))
      {
        g_wake.wait_for(lock, kMaxSleep, [seen] { return g_enqueues.load() != seen; });
      }
      g_sleeping.store(false);
    }
    if (g_enqueues.load() != seen)
    {
      for (uint32_t i = 0; i < kCommitPolls && Empty(base); ++i)
      {
        std::this_thread::yield();
      }
    }
  }
} // namespace

// FRingBuffer::AllocationContext (r3 = context, r4 = ring buffer, r5 = size).
REX_HOOK_RAW(sub_822FE4D0)
{
  const bool render_command = ctx.r4.u32 == kRenderCommandBuffer;
  __imp__sub_822FE4D0(ctx, base);
  if (render_command)
  {
    g_enqueues.fetch_add(1);
    if (g_sleeping.load())
    {
      // Taking the lock waits until the sleeper is inside wait_for.
      std::lock_guard lock(g_mutex);
      g_wake.notify_one();
    }
  }
}

// TickRenderingTickables: only the rendering thread's loop calls it, each
// time it found the command buffer empty.
REX_HOOK_RAW(sub_8252CDA8)
{
  __imp__sub_8252CDA8(ctx, base);
  if (REXCVAR_GET(ao2_render_idle_sleep))
  {
    SleepUntilEnqueue(base);
  }
}
