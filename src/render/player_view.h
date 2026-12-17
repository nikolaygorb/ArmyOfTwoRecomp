#pragma once

#include <array>
#include <cstdint>

// The last player view the game made (ULocalPlayer::CalcSceneView), for
// turning a point of the picture into a ray in the world.
namespace ao2::render::view
{
  using Vec3 = std::array<double, 3>;

  // Main thread, right after CalcSceneView made `scene_view` (FSceneView*).
  void Note(const uint8_t *base, uint32_t scene_view);

  // The ray through the point frame_x, frame_y (0..1 across the whole picture)
  // of the last view; false when there is none or the point is outside it.
  bool RayThrough(double frame_x, double frame_y, Vec3 &origin, Vec3 &direction);
} // namespace ao2::render::view
