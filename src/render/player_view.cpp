#include "render/player_view.h"

#include <cmath>
#include <utility>

#include "common/memory.h"

namespace ao2::render::view
{
  namespace
  {
    using Matrix = std::array<double, 16>; // row vectors, row-major

    // FSceneView: the view's rect in the frame's pixels, ViewMatrix, ProjectionMatrix.
    constexpr uint32_t kViewRect = 28;
    constexpr uint32_t kViewMatrix = 64;
    constexpr uint32_t kProjectionMatrix = 128;
    // The game's back buffer, whatever the window or display_aspect.
    constexpr double kFrameWidth = 1280.0, kFrameHeight = 720.0;

    struct Snapshot
    {
      bool valid = false;
      double x = 0, y = 0, width = 0, height = 0;
      Matrix clip_to_world{};
    } g_last; // main thread only

    Matrix Multiply(const Matrix &a, const Matrix &b)
    {
      Matrix m{};
      for (int r = 0; r < 4; ++r)
      {
        for (int c = 0; c < 4; ++c)
        {
          for (int k = 0; k < 4; ++k)
          {
            m[r * 4 + c] += a[r * 4 + k] * b[k * 4 + c];
          }
        }
      }
      return m;
    }

    // Gauss-Jordan with partial pivoting; false for a singular matrix.
    bool Invert(Matrix m, Matrix &out)
    {
      out = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
      for (int c = 0; c < 4; ++c)
      {
        int pivot = c;
        for (int r = c + 1; r < 4; ++r)
        {
          if (std::fabs(m[r * 4 + c]) > std::fabs(m[pivot * 4 + c]))
          {
            pivot = r;
          }
        }
        if (std::fabs(m[pivot * 4 + c]) < 1e-12)
        {
          return false;
        }
        for (int k = 0; k < 4; ++k)
        {
          std::swap(m[c * 4 + k], m[pivot * 4 + k]);
          std::swap(out[c * 4 + k], out[pivot * 4 + k]);
        }
        const double scale = 1.0 / m[c * 4 + c];
        for (int k = 0; k < 4; ++k)
        {
          m[c * 4 + k] *= scale;
          out[c * 4 + k] *= scale;
        }
        for (int r = 0; r < 4; ++r)
        {
          const double f = m[r * 4 + c];
          if (r == c || f == 0.0)
          {
            continue;
          }
          for (int k = 0; k < 4; ++k)
          {
            m[r * 4 + k] -= f * m[c * 4 + k];
            out[r * 4 + k] -= f * out[c * 4 + k];
          }
        }
      }
      return true;
    }

    Matrix Load(const uint8_t *base, uint32_t address)
    {
      Matrix m;
      for (uint32_t i = 0; i < 16; ++i)
      {
        m[i] = mem::LoadF32(base, address + i * 4);
      }
      return m;
    }

    Vec3 Unproject(const Matrix &clip_to_world, double x, double y, double z)
    {
      const double clip[4] = {x, y, z, 1.0};
      double world[4] = {};
      for (int c = 0; c < 4; ++c)
      {
        for (int k = 0; k < 4; ++k)
        {
          world[c] += clip[k] * clip_to_world[k * 4 + c];
        }
      }
      return {world[0] / world[3], world[1] / world[3], world[2] / world[3]};
    }
  } // namespace

  void Note(const uint8_t *base, uint32_t scene_view)
  {
    Snapshot s;
    s.x = mem::LoadF32(base, scene_view + kViewRect);
    s.y = mem::LoadF32(base, scene_view + kViewRect + 4);
    s.width = mem::LoadF32(base, scene_view + kViewRect + 8);
    s.height = mem::LoadF32(base, scene_view + kViewRect + 12);
    const Matrix view_projection =
        Multiply(Load(base, scene_view + kViewMatrix), Load(base, scene_view + kProjectionMatrix));
    s.valid = s.width > 0 && s.height > 0 && Invert(view_projection, s.clip_to_world);
    g_last = s;
  }

  bool RayThrough(double frame_x, double frame_y, Vec3 &origin, Vec3 &direction)
  {
    const Snapshot &s = g_last;
    if (!s.valid)
    {
      return false;
    }
    const double x = ((frame_x * kFrameWidth - s.x) / s.width) * 2.0 - 1.0;
    const double y = 1.0 - ((frame_y * kFrameHeight - s.y) / s.height) * 2.0;
    if (std::fabs(x) > 1.0 || std::fabs(y) > 1.0)
    {
      return false;
    }
    // Two depths in front of the camera: the projection has no far plane.
    origin = Unproject(s.clip_to_world, x, y, 0.0);
    const Vec3 farther = Unproject(s.clip_to_world, x, y, 0.5);
    double length = 0.0;
    for (int i = 0; i < 3; ++i)
    {
      direction[i] = farther[i] - origin[i];
      length += direction[i] * direction[i];
    }
    length = std::sqrt(length);
    if (!std::isfinite(length) || length <= 0.0)
    {
      return false;
    }
    for (double &d : direction)
    {
      d /= length;
    }
    return true;
  }
} // namespace ao2::render::view
