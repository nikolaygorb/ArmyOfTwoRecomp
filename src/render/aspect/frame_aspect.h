#pragma once

#include <cstdint>

// Ultrawide (display_aspect). The game keeps its 1280x720 frame and the
// presenter shows it at the wider shape, so everything drawn into it is
// narrowed first: the cameras see more at the sides, the 2D made for 16:9
// keeps its shape in the middle.
namespace ao2::render::aspect
{
  // 16:9 as a share of the frame's shape, 1 while the frame is 16:9.
  float DesignShare();
  bool IsWide();

  // Follows display_aspect. Once a frame on the main thread, before its views
  // are made.
  void Update();

  // Narrows what a projection (row vectors) draws around the frame's centre.
  void NarrowToDesign(uint8_t *base, uint32_t matrix);
} // namespace ao2::render::aspect
