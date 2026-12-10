#pragma once

#include <rex/platform.h>

namespace ao2
{
  inline void CpuPause(int count)
  {
    for (int i = 0; i < count; ++i)
    {
#if REX_ARCH_AMD64
      _mm_pause();
#elif REX_ARCH_ARM64
      __asm__ volatile("yield");
#endif
    }
  }
} // namespace ao2
