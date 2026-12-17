#include <rex/hook.h>

#include "common/memory.h"
#include "render/aspect/frame_aspect.h"
#include "render/aspect/frame_canvas.h"

REX_EXTERN(__imp__sub_825DB750);
REX_EXTERN(__imp__sub_827D8030);
REX_EXTERN(__imp__sub_823A54A0);

namespace
{
  using ao2::mem::LoadF32;
  using ao2::mem::LoadU32;
  using ao2::mem::StoreF32;

  constexpr uint32_t kViewWidth = 36; // FSceneView

  // USceneCapture2DComponent.
  constexpr uint32_t kCaptureFlags = 124;
  constexpr uint32_t kCaptureUpdatesMatrices = 0x20000000;
  constexpr uint32_t kCaptureFarPlane = 140;
  constexpr uint32_t kCaptureProjection = 224;
  // Set by AO2PlayerControllerNative.ToggleGPS for its capture alone.
  constexpr float kGpsFarPlane = 500000.0f;
} // namespace

// A sprite of the blood and raindrops on the lens (r5 = view, f1, f2 = position,
// f3, f4 = size). The game makes them square by the view's width, the frame's
// shape is not in it: they still fall all over the wide frame, at their size.
REX_HOOK_RAW(sub_825DB750)
{
  const double share = ao2::render::aspect::DesignShare();
  const uint32_t view = ctx.r5.u32;
  const float width = LoadF32(base, view + kViewWidth);
  ctx.f2.f64 = double(float(ctx.f2.f64 * share));
  ctx.f3.f64 = double(float(ctx.f3.f64 * share));
  ctx.f4.f64 = double(float(ctx.f4.f64 * share));
  StoreF32(base, view + kViewWidth, float(width / share));
  __imp__sub_825DB750(ctx, base);
  StoreF32(base, view + kViewWidth, width);
}

// USceneCapture2DComponent's projection (r3 = component). The GPS is a capture
// of the player's view laid over the whole frame: it has to see as wide.
REX_HOOK_RAW(sub_827D8030)
{
  const uint32_t capture = ctx.r3.u32;
  __imp__sub_827D8030(ctx, base);
  if ((LoadU32(base, capture + kCaptureFlags) & kCaptureUpdatesMatrices) &&
      LoadF32(base, capture + kCaptureFarPlane) == kGpsFarPlane)
  {
    ao2::render::aspect::NarrowToDesign(base, capture + kCaptureProjection);
  }
}

// The partner's picture-in-picture (r3 = HUD item, f1-f4 = rect in HUD pixels)
// is cut out of the scene: it is sent to the renderer, which knows nothing of
// the narrowed HUD, and showed as a black box beside the picture.
REX_HOOK_RAW(sub_823A54A0)
{
  using namespace ao2::render::aspect;
  if (DrawingWideFrame())
  {
    const float left = ToFramePixel(base, float(ctx.f1.f64));
    const float right = ToFramePixel(base, float(ctx.f1.f64 + ctx.f3.f64));
    ctx.f1.f64 = double(left);
    ctx.f3.f64 = double(right - left);
  }
  __imp__sub_823A54A0(ctx, base);
}
