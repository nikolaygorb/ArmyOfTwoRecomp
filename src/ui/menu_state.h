#pragma once

#include <cstdint>
#include <vector>

namespace ao2::ui
{
  // The scene client's ActiveScenes, bottom first. Main thread; false (and
  // nothing) when the UI cannot be read yet.
  bool ActiveScenes(const uint8_t *base, std::vector<uint32_t> &scenes);
} // namespace ao2::ui
