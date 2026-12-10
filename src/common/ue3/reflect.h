#pragma once

#include <cstdint>

namespace ao2::ue3
{
  // The UClass (or script struct) named `name`, 0 if none is loaded yet.
  uint32_t FindClass(const uint8_t *base, const char *name);

  // Offset of property `prop` declared by `cls` ("Actor", "Location"), -1 if
  // not found.
  int32_t PropertyOffset(const uint8_t *base, const char *cls, const char *prop);

  // A property: its offset, and for a bool its bit in the word there.
  struct Field
  {
    int32_t offset = -1;
    uint32_t mask = 0;

    bool IsBool() const { return offset >= 0 && mask != 0; }
  };
  Field FindField(const uint8_t *base, const char *cls, const char *prop);

  // The value of a found bool property of `object` (false when not found).
  bool ReadBool(const uint8_t *base, uint32_t object, const Field &field);
} // namespace ao2::ue3
