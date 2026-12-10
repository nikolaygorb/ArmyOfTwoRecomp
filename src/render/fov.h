#pragma once

namespace rex::ui
{
  class ImGuiDrawer;
} // namespace rex::ui

namespace ao2::render::fov
{
  constexpr double kGameFov = 70.0; // on foot
  constexpr double kFovMin = 40.0;
  constexpr double kFovMax = 130.0;

  // The FOV drawn for the game's `game_fov` (degrees) with ao2_fov,
  // ao2_fov_aim and ao2_fov_scope applied.
  float Drawn(float game_fov);

  // The last player's view, degrees: the game's FOV and the drawn one
  // (0 until the first view).
  float LastGameFov();
  float LastDrawnFov();

  // Registers the dialog hotkey (bind_fov_settings, default F6).
  void Init(rex::ui::ImGuiDrawer *drawer);

  bool IsOpen();

  // Closes the dialog. Must run while the ImGui drawer is still alive.
  void Shutdown();
} // namespace ao2::render::fov
