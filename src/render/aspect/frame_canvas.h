#pragma once

#include <cstdint>

#include "common/memory.h"

// The FCanvas a frame's 2D is drawn with, narrowed to 16:9 (frame_canvas.cpp).
namespace ao2::render::aspect
{
  constexpr uint32_t kCanvasTarget = 4;
  constexpr uint32_t kCanvasTransforms = 16; // TArray<FMatrix>: data, count
  constexpr uint32_t kCanvasMainTarget = 48;
  constexpr uint32_t kMatrixSize = 64;
  constexpr uint32_t kMatrixTranslateX = 48;

  // Clip space: -1 is the frame's left edge, 1 its right one.
  struct Span
  {
    float left = -1.0f;
    float right = 1.0f;
  };

  inline uint32_t BaseTransform(const uint8_t *base, uint32_t canvas)
  {
    return mem::LoadU32(base, canvas + kCanvasTransforms);
  }

  inline uint32_t TopTransform(const uint8_t *base, uint32_t canvas)
  {
    const uint32_t count = mem::LoadU32(base, canvas + kCanvasTransforms + 4);
    return BaseTransform(base, canvas) + (count ? count - 1 : 0) * kMatrixSize;
  }

  // Inside a wide frame's draw, on its thread.
  bool DrawingWideFrame();

  // `canvas` draws to the frame now, not to a render target texture.
  bool DrawsToFrame(const uint8_t *base, uint32_t canvas);

  // The frame's part that belongs to the player whose HUD is drawn.
  Span HudView();

  // Where an x of the frame's canvas, as it is transformed now, lands in the
  // frame's pixels (what the scene renderer is given).
  float ToFramePixel(const uint8_t *base, float canvas_x);
} // namespace ao2::render::aspect
