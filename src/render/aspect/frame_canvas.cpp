#include "render/aspect/frame_canvas.h"

#include <rex/hook.h>

#include "render/aspect/frame_aspect.h"

REX_EXTERN(__imp__sub_827900D0);
REX_EXTERN(__imp__sub_82641840);
REX_EXTERN(__imp__sub_8264EF40);
REX_EXTERN(__imp__sub_82622E20);
REX_EXTERN(__imp__sub_8260C480);

namespace ao2::render::aspect
{
  namespace
  {
    // Where the menus are drawn when the scene client has a post-process: the
    // whole frame is copied from it afterwards.
    constexpr uint32_t kUiPostProcessTarget = 0x831217FC;

    // Return addresses: a player's HUD transform in sub_827900D0, the
    // projection of the UI's 3D meshes in sub_82493B60.
    constexpr uint32_t kAfterHudTransform = 0x827916C4;
    constexpr uint32_t kAfterUiMeshProjection = 0x82493CD0;

    // The HUD loop of sub_827900D0 keeps its view's rect in its stack frame
    // (ints, frame pixels); the view itself is only in a local of the C++ code.
    constexpr uint32_t kStackViewX = 304;
    constexpr uint32_t kStackViewWidth = 208;

    constexpr uint32_t kCanvasClipX = 80; // UCanvas

    thread_local bool t_drawing = false;
    thread_local uint32_t t_canvas = 0;
    thread_local Span t_hud_view;

    // Split-screen views lie side by side in co-op sniping: each HUD is
    // narrowed around its own view's centre, or it would leave its crosshair.
    void CentreHudOnView(uint8_t *base, uint32_t canvas, uint32_t stack, uint32_t transform)
    {
      const float share = DesignShare();
      const float clip_per_pixel = mem::LoadF32(base, BaseTransform(base, canvas)) / share;
      const float x = float(int32_t(mem::LoadU32(base, stack + kStackViewX)));
      const float width = float(int32_t(mem::LoadU32(base, stack + kStackViewWidth)));
      t_hud_view = {x * clip_per_pixel - 1.0f, (x + width) * clip_per_pixel - 1.0f};
      const float centre = (t_hud_view.left + t_hud_view.right) * 0.5f;
      mem::StoreF32(base, transform + kMatrixTranslateX,
                    (1.0f + centre / share) / clip_per_pixel - width * 0.5f);
    }
  } // namespace

  bool DrawingWideFrame() { return t_drawing; }

  bool DrawsToFrame(const uint8_t *base, uint32_t canvas)
  {
    const uint32_t target = mem::LoadU32(base, canvas + kCanvasTarget);
    return target == mem::LoadU32(base, canvas + kCanvasMainTarget) ||
           target == kUiPostProcessTarget;
  }

  Span HudView() { return t_hud_view; }

  float ToFramePixel(const uint8_t *base, float canvas_x)
  {
    const uint32_t top = TopTransform(base, t_canvas);
    const uint32_t frame = BaseTransform(base, t_canvas);
    const float clip = (canvas_x * mem::LoadF32(base, top) + mem::LoadF32(base, top + kMatrixTranslateX)) /
                       mem::LoadF32(base, top + 60);
    const float share = DesignShare();
    return (clip - mem::LoadF32(base, frame + kMatrixTranslateX) / share) /
           (mem::LoadF32(base, frame) / share);
  }
} // namespace ao2::render::aspect

// UGameViewportClient::Draw(r4 = viewport, r5 = canvas): views, HUDs, menus.
REX_HOOK_RAW(sub_827900D0)
{
  using namespace ao2::render::aspect;
  Update();
  t_drawing = IsWide();
  t_canvas = ctx.r5.u32;
  t_hud_view = {};
  NarrowToDesign(base, BaseTransform(base, ctx.r5.u32));
  __imp__sub_827900D0(ctx, base);
  t_drawing = false;
}

// FCanvas::PushAbsoluteTransform(r3 = canvas, r4 = matrix).
REX_HOOK_RAW(sub_82641840)
{
  using namespace ao2::render::aspect;
  if (t_drawing && uint32_t(ctx.lr) == kAfterHudTransform)
  {
    CentreHudOnView(base, ctx.r3.u32, ctx.r1.u32, ctx.r4.u32);
  }
  __imp__sub_82641840(ctx, base);
}

// FCanvas::SetBaseTransform(r3 = canvas): the menus bring their own.
REX_HOOK_RAW(sub_8264EF40)
{
  using namespace ao2::render::aspect;
  const uint32_t canvas = ctx.r3.u32;
  __imp__sub_8264EF40(ctx, base);
  if (t_drawing && DrawsToFrame(base, canvas))
  {
    NarrowToDesign(base, BaseTransform(base, canvas));
  }
}

// FCanvas::CalcProjectionMatrix(r3 = result).
REX_HOOK_RAW(sub_82622E20)
{
  using namespace ao2::render::aspect;
  const uint32_t matrix = ctx.r3.u32;
  const bool ui_meshes = uint32_t(ctx.lr) == kAfterUiMeshProjection;
  __imp__sub_82622E20(ctx, base);
  if (ui_meshes)
  {
    NarrowToDesign(base, matrix);
  }
}

// UCanvas::Project(r3 = canvas, r4 = world location, r5 = pixel): name tags and
// objective markers go over what they mark in the wide view.
REX_HOOK_RAW(sub_8260C480)
{
  using namespace ao2::render::aspect;
  const uint32_t canvas = ctx.r3.u32;
  const uint32_t pixel = ctx.r5.u32;
  __imp__sub_8260C480(ctx, base);
  if (t_drawing)
  {
    const float centre = ao2::mem::LoadF32(base, canvas + kCanvasClipX) * 0.5f;
    const float x = ao2::mem::LoadF32(base, pixel);
    ao2::mem::StoreF32(base, pixel, centre + (x - centre) / DesignShare());
  }
}
