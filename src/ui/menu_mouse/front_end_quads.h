#pragma once

#include <cstdint>

// The front end's menus are drawn into render targets shown on flat quads of
// the Shell level (shell.xxx, 00_shell.*_t SkeletalMeshes of one bone): a
// point of the picture is a point of the texture where the camera's ray
// meets that quad.
namespace ao2::ui::menu
{
  // u, v from 0 to 1 across `render_target` (a TextureRenderTarget2D) where the
  // picture's point frame_x, frame_y (0..1) shows it; false if it isn't there.
  bool TexturePoint(const uint8_t *base, uint32_t render_target, double frame_x, double frame_y,
                    double &u, double &v);
} // namespace ao2::ui::menu
