#pragma once

#include <bit>
#include <cstdint>
#include <cstring>

namespace ao2::mem
{
  inline uint32_t LoadU32(const uint8_t *base, uint32_t address)
  {
    uint32_t v;
    std::memcpy(&v, base + address, 4);
    return std::byteswap(v);
  }

  inline void StoreU32(uint8_t *base, uint32_t address, uint32_t value)
  {
    const uint32_t v = std::byteswap(value);
    std::memcpy(base + address, &v, 4);
  }

  inline uint64_t LoadU64(const uint8_t *base, uint32_t address)
  {
    uint64_t v;
    std::memcpy(&v, base + address, 8);
    return std::byteswap(v);
  }

  inline float LoadF32(const uint8_t *base, uint32_t address)
  {
    return std::bit_cast<float>(LoadU32(base, address));
  }

  inline void StoreF32(uint8_t *base, uint32_t address, float value)
  {
    StoreU32(base, address, std::bit_cast<uint32_t>(value));
  }

  inline double LoadF64(const uint8_t *base, uint32_t address)
  {
    return std::bit_cast<double>(LoadU64(base, address));
  }

  inline void StoreF64(uint8_t *base, uint32_t address, double value)
  {
    const uint64_t v = std::byteswap(std::bit_cast<uint64_t>(value));
    std::memcpy(base + address, &v, 8);
  }

  // Game objects live on the guest heap: a value outside it read where a
  // pointer is expected is a stale or broken reference.
  inline bool IsHeapPointer(uint32_t p)
  {
    return p >= 0x40000000 && p < 0x80000000 && !(p & 3);
  }

  // Native classes are static objects in the executable's data, the rest is
  // on the heap.
  inline bool IsObjectPointer(uint32_t p)
  {
    return p >= 0x40000000 && p < 0x90000000 && !(p & 3);
  }
} // namespace ao2::mem
