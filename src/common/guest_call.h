#pragma once

#include <cstdint>
#include <initializer_list>

#include <rex/ppc.h>

namespace ao2::call
{
  // Calls `function` with r3, r4, ... set from `args` and returns r3. The
  // hook's context is restored afterwards, and the callee runs on a stack
  // below the hook's caller so it cannot overwrite that caller's frame.
  uint32_t Function(PPCContext &ctx, uint8_t *base, uint32_t function,
                    std::initializer_list<uint64_t> args);

  // object->vtable[slot / 4](object, args...).
  uint32_t Virtual(PPCContext &ctx, uint8_t *base, uint32_t object, uint32_t slot,
                   std::initializer_list<uint64_t> args = {});

  // A stack top for a guest call made by hand (floating-point arguments).
  inline uint32_t ScratchStack(const PPCContext &ctx)
  {
    return (ctx.r1.u32 - 1024) & ~15u;
  }
} // namespace ao2::call
