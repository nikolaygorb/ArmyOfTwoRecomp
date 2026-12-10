#include "common/guest_call.h"

#include <array>

#include <rex/runtime.h>

#include "common/memory.h"

namespace ao2::call
{
  namespace
  {
    constexpr size_t kMaxArgs = 8; // r3..r10

    uint32_t Invoke(PPCContext &ctx, uint8_t *base, uint32_t function,
                    const std::array<uint64_t, kMaxArgs> &args, size_t count)
    {
      const PPCContext saved = ctx;
      ctx.r1.u64 = ScratchStack(ctx);
      PPCRegister *regs[kMaxArgs] = {&ctx.r3, &ctx.r4, &ctx.r5, &ctx.r6,
                                     &ctx.r7, &ctx.r8, &ctx.r9, &ctx.r10};
      for (size_t i = 0; i < count; ++i)
      {
        regs[i]->u64 = args[i];
      }
      rex::runtime::ResolveIndirectFunction(function)(ctx, base);
      const uint32_t result = ctx.r3.u32;
      ctx = saved;
      return result;
    }

    size_t Append(std::array<uint64_t, kMaxArgs> &out, size_t count,
                  std::initializer_list<uint64_t> args)
    {
      for (const uint64_t arg : args)
      {
        if (count < kMaxArgs)
        {
          out[count++] = arg;
        }
      }
      return count;
    }
  } // namespace

  uint32_t Function(PPCContext &ctx, uint8_t *base, uint32_t function,
                    std::initializer_list<uint64_t> args)
  {
    std::array<uint64_t, kMaxArgs> regs{};
    return Invoke(ctx, base, function, regs, Append(regs, 0, args));
  }

  uint32_t Virtual(PPCContext &ctx, uint8_t *base, uint32_t object, uint32_t slot,
                   std::initializer_list<uint64_t> args)
  {
    std::array<uint64_t, kMaxArgs> regs{object};
    const uint32_t function = mem::LoadU32(base, mem::LoadU32(base, object) + slot);
    return Invoke(ctx, base, function, regs, Append(regs, 1, args));
  }
} // namespace ao2::call
