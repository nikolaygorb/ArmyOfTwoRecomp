#pragma once

#include <cstdint>

#include <rex/ppc.h>

namespace ao2::pad_poll
{
  // `ctx` is the pad poll's: r3 = the viewport (+52 its input receiver).
  using Tick = void (*)(PPCContext &ctx, uint8_t *base);

  // A module's work, registered at static initialization:
  //   const ao2::pad_poll::Registration kTick{&OnMainThread, &OnOtherThread};
  struct Registration
  {
    explicit Registration(Tick main, Tick other = nullptr);
  };

  void RunMainThread(PPCContext &ctx, uint8_t *base);
  void RunOtherThreads(PPCContext &ctx, uint8_t *base);

  // The calling thread is the game's entry-point thread.
  bool IsMainThread();
} // namespace ao2::pad_poll
