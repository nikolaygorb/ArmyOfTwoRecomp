#include "render/fov.h"

#include <atomic>
#include <cmath>

#include <rex/cvar.h>
#include <rex/hook.h>

#include "common/memory.h"
#include "common/ue3/engine.h"
#include "common/ue3/reflect.h"
#include "render/aspect/frame_aspect.h"
#include "render/player_view.h"

REXCVAR_DEFINE_DOUBLE(ao2_fov, 70.0, "Gameplay",
                      "Field of view on foot in degrees (the game's: 70); zoomed views are widened "
                      "in proportion. Only the drawn view, the game state is not changed")
    .range(ao2::render::fov::kFovMin, ao2::render::fov::kFovMax)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_DOUBLE(ao2_fov_aim, 1.0, "Gameplay",
                      "How much aiming narrows the field of view: 1 = as the game (precision aim "
                      "40 deg), 0.5 = half as much, 0 = not at all. The sniper scope is not changed")
    .range(0.0, 1.0)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_DOUBLE(ao2_fov_scope, 25.0, "Gameplay",
                      "The game's field of view under this many degrees is a scope: ao2_fov and "
                      "ao2_fov_aim leave it alone")
    .range(0.0, 70.0)
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_BOOL(ao2_fov_crosshair_fix, true, "Gameplay",
                    "With a field of view other than the game's: shift the picture so that the "
                    "hip-fire crosshair stays over where the shots go")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REX_EXTERN(__imp__sub_82784BD8);
REX_EXTERN(__imp__sub_823D73C8);
REX_EXTERN(__imp__sub_823D6EC0);

namespace
{
  using ao2::render::fov::kGameFov;

  constexpr double kHalfDegree = 3.14159265358979323846 / 360.0;
  constexpr uint8_t kReticleInViewport = 7; // CROSSHAIRPOSITION_ViewportLocation
  // FPerspectiveMatrix: M[2][0], M[2][1].
  constexpr uint32_t kMatrixShiftX = 32;
  constexpr uint32_t kMatrixShiftY = 36;

  struct LensShift
  {
    bool on = false;
    float x = 0.0f;
    float y = 0.0f;
  };

  thread_local bool t_in_scene_view = false;
  thread_local LensShift t_shift;

  std::atomic<float> g_game_fov{0.0f};
  std::atomic<float> g_drawn_fov{0.0f};

  bool Plausible(float fov)
  {
    return fov > 1.0f && fov < 170.0f;
  }

  // Viewport fractions of the hip crosshair, if the HUD places it there.
  bool CrosshairInViewport(const uint8_t *base, uint32_t controller, float &u, float &v)
  {
    const int32_t params =
        ao2::ue3::PropertyOffset(base, "AO2PlayerControllerNative", "HUDControlParameters");
    const int32_t position =
        ao2::ue3::PropertyOffset(base, "SHUDControlParameters", "ReticulePosition");
    const int32_t location =
        ao2::ue3::PropertyOffset(base, "SHUDControlParameters", "ReticuleViewportLocation");
    if (params < 0 || position < 0 || location < 0 ||
        base[controller + uint32_t(params + position)] != kReticleInViewport)
    {
      return false;
    }
    u = ao2::mem::LoadF32(base, controller + uint32_t(params + location));
    v = ao2::mem::LoadF32(base, controller + uint32_t(params + location) + 4);
    return u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f;
  }

  LensShift ShiftFor(const uint8_t *base, uint32_t controller, float game, float drawn)
  {
    float u = 0.0f, v = 0.0f;
    if (drawn == game || !REXCVAR_GET(ao2_fov_crosshair_fix) ||
        !CrosshairInViewport(base, controller, u, v))
    {
      return {};
    }
    const double keep = std::tan(game * kHalfDegree) / std::tan(drawn * kHalfDegree);
    const double cx = u * 2.0 - 1.0;
    const double cy = 1.0 - v * 2.0;
    return {true, float(cx * (1.0 - keep)), float(cy * (1.0 - keep))};
  }

  bool KeepsGameFraming(const uint8_t *base, uint32_t controller)
  {
    const ao2::ue3::Field cinematic =
        ao2::ue3::FindField(base, "PlayerController", "bCinematicMode");
    return ao2::ue3::ReadBool(base, controller, cinematic) || ao2::ue3::InShell(base);
  }

  void AddToMatrix(uint8_t *base, uint32_t address, float value)
  {
    ao2::mem::StoreF32(base, address, ao2::mem::LoadF32(base, address) + value);
  }
} // namespace

namespace ao2::render::fov
{
  float Drawn(float game_fov)
  {
    const double hip = REXCVAR_GET(ao2_fov);
    const double aim = REXCVAR_GET(ao2_fov_aim);
    if ((hip == kGameFov && aim == 1.0) || !Plausible(game_fov) ||
        game_fov < REXCVAR_GET(ao2_fov_scope))
    {
      return game_fov;
    }
    double fov = game_fov;
    if (fov < kGameFov)
    {
      fov = kGameFov - (kGameFov - fov) * aim;
    }
    const double t = std::tan(fov * kHalfDegree) * std::tan(hip * kHalfDegree) /
                     std::tan(kGameFov * kHalfDegree);
    return float(std::atan(t) / kHalfDegree);
  }

  float LastGameFov() { return g_game_fov.load(std::memory_order_relaxed); }
  float LastDrawnFov() { return g_drawn_fov.load(std::memory_order_relaxed); }
} // namespace ao2::render::fov

// ULocalPlayer::CalcSceneView (r3 = local player) -> r3 = its FSceneView: the drawn view.
REX_HOOK_RAW(sub_82784BD8)
{
  const bool outer = t_in_scene_view;
  t_in_scene_view = true;
  __imp__sub_82784BD8(ctx, base);
  t_in_scene_view = outer;
  if (ctx.r3.u32)
  {
    ao2::render::view::Note(base, ctx.r3.u32);
  }
  t_shift = {};
}

// eventGetFOVAngle (r3 = controller) -> f1, degrees.
REX_HOOK_RAW(sub_823D73C8)
{
  const uint32_t controller = ctx.r3.u32;
  __imp__sub_823D73C8(ctx, base);
  t_shift = {};
  if (!t_in_scene_view || !controller || KeepsGameFraming(base, controller))
  {
    return;
  }
  const float game = float(ctx.f1.f64);
  const float drawn = ao2::render::fov::Drawn(game);
  g_game_fov.store(game, std::memory_order_relaxed);
  g_drawn_fov.store(drawn, std::memory_order_relaxed);
  t_shift = ShiftFor(base, controller, game, drawn);
  ctx.f1.f64 = drawn;
}

// FPerspectiveMatrix(r3 = matrix, f1 = half FOV, f2 = width, f3 = height, f4 = near).
REX_HOOK_RAW(sub_823D6EC0)
{
  const uint32_t matrix = ctx.r3.u32;
  __imp__sub_823D6EC0(ctx, base);
  if (!t_in_scene_view)
  {
    return;
  }
  if (t_shift.on)
  {
    AddToMatrix(base, matrix + kMatrixShiftX, t_shift.x);
    AddToMatrix(base, matrix + kMatrixShiftY, t_shift.y);
    t_shift = {};
  }
  // After the shift: it is made for the 16:9 part the crosshair is drawn in.
  ao2::render::aspect::NarrowToDesign(base, matrix);
}
