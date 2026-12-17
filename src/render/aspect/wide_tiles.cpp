
#include <rex/hook.h>

#include "common/memory.h"
#include "render/aspect/frame_aspect.h"
#include "render/aspect/frame_canvas.h"

REX_EXTERN(__imp__sub_82641CB8);
REX_EXTERN(__imp__sub_82641E08);
REX_EXTERN(__imp__sub_82642940);
REX_EXTERN(__imp__sub_82642AE8);

// Layers drawn over a whole view (scopes, fades, dimmed menus) end at the 16:9
// part once narrowed. Their outermost column is drawn on to the view's sides:
// it is black for the scopes, and their textures are a mirrored quarter, so
// wider texture coordinates would show a second scope there.
namespace
{
  using namespace ao2::render::aspect;
  using ao2::mem::LoadF32;
  using ao2::mem::LoadU32;

  using DrawFunction = void (*)(PPCContext &ctx, uint8_t *base);

  // Calls in sub_827900D0 that black out what no view covers.
  constexpr uint32_t kViewBordersBegin = 0x82790DA0;
  constexpr uint32_t kViewBordersEnd = 0x82791080;

  // FCanvas tile arguments on the caller's stack.
  constexpr uint32_t kTileColor = 92; // FLinearColor*
  constexpr uint32_t kTileTexture = 100;

  constexpr float kEdgeTolerance = 0.005f;

  thread_local bool t_hud_tile = false;

  struct HudTile
  {
    HudTile() { t_hud_tile = true; }
    ~HudTile() { t_hud_tile = false; }
  };

  // Tile corner, size, texture corner, texture size, as the canvas takes them.
  struct Tile
  {
    double x, y, width, height, u, v, u_size, v_size;

    static Tile Read(const PPCContext &ctx)
    {
      return {ctx.f1.f64, ctx.f2.f64, ctx.f3.f64, ctx.f4.f64,
              ctx.f5.f64, ctx.f6.f64, ctx.f7.f64, ctx.f8.f64};
    }

    void Draw(DrawFunction draw, uint32_t canvas, PPCContext &ctx, uint8_t *base) const
    {
      ctx.r3.u64 = canvas;
      ctx.f1.f64 = x;
      ctx.f2.f64 = y;
      ctx.f3.f64 = width;
      ctx.f4.f64 = height;
      ctx.f5.f64 = u;
      ctx.f6.f64 = v;
      ctx.f7.f64 = u_size;
      ctx.f8.f64 = v_size;
      draw(ctx, base);
    }

    Tile Column(double from, double to, double at_u) const
    {
      return {from, y, to - from, height, at_u, v, 0.0, v_size};
    }
  };

  // Canvas x <-> clip x of an unrotated transform.
  struct Axis
  {
    float scale = 0.0f;
    float offset = 0.0f;

    Axis(const uint8_t *base, uint32_t matrix)
    {
      const float w = LoadF32(base, matrix + 60);
      const bool rotated = LoadF32(base, matrix + 4) != 0.0f || LoadF32(base, matrix + 16) != 0.0f;
      if (!rotated && w != 0.0f)
      {
        scale = LoadF32(base, matrix) / w;
        offset = LoadF32(base, matrix + kMatrixTranslateX) / w;
      }
    }

    bool Valid() const { return scale > 0.0f; }
    float ToClip(double x) const { return float(x) * scale + offset; }
    float ToCanvas(float clip) const { return (clip - offset) / scale; }
  };

  bool Covers(const Span &tile, const Span &view)
  {
    const float centre = (view.left + view.right) * 0.5f;
    const float half = (view.right - view.left) * 0.5f * DesignShare() - kEdgeTolerance;
    return tile.left <= centre - half && tile.right >= centre + half;
  }

  void DrawToSides(DrawFunction draw, PPCContext &ctx, uint8_t *base)
  {
    const uint32_t canvas = ctx.r3.u32;
    const Tile tile = Tile::Read(ctx);
    const Axis axis(base, TopTransform(base, canvas));
    draw(ctx, base);
    if (!axis.Valid())
    {
      return;
    }
    const Span drawn{axis.ToClip(tile.x), axis.ToClip(tile.x + tile.width)};
    const Span frame;
    const Span view = Covers(drawn, frame) ? frame : HudView();
    if (!Covers(drawn, view))
    {
      return;
    }
    if (drawn.left > view.left)
    {
      tile.Column(axis.ToCanvas(view.left), tile.x, tile.u).Draw(draw, canvas, ctx, base);
    }
    if (drawn.right < view.right)
    {
      tile.Column(tile.x + tile.width, axis.ToCanvas(view.right), tile.u + tile.u_size)
          .Draw(draw, canvas, ctx, base);
    }
  }

  // No picture that its repeated edge could smear.
  bool IsPlain(const PPCContext &ctx, const uint8_t *base)
  {
    if (!LoadU32(base, ctx.r1.u32 + kTileTexture))
    {
      return true;
    }
    const uint32_t color = LoadU32(base, ctx.r1.u32 + kTileColor);
    return LoadF32(base, color) == 0.0f && LoadF32(base, color + 4) == 0.0f &&
           LoadF32(base, color + 8) == 0.0f;
  }

  // The views are not narrowed, so neither are the borders around them.
  void WidenBorder(PPCContext &ctx, const uint8_t *base)
  {
    const float share = DesignShare();
    const float centre = share / LoadF32(base, BaseTransform(base, ctx.r3.u32));
    ctx.f1.f64 = double(float(centre + (ctx.f1.f64 - centre) / share));
    ctx.f3.f64 = double(float(ctx.f3.f64 / share));
  }
} // namespace

// FCanvas::DrawTile(r3 = canvas, f1-f8 = tile).
REX_HOOK_RAW(sub_82641CB8)
{
  const uint32_t caller = uint32_t(ctx.lr);
  if (!DrawingWideFrame() || !DrawsToFrame(base, ctx.r3.u32))
  {
    __imp__sub_82641CB8(ctx, base);
  }
  else if (caller > kViewBordersBegin && caller <= kViewBordersEnd)
  {
    WidenBorder(ctx, base);
    __imp__sub_82641CB8(ctx, base);
  }
  else if (t_hud_tile || IsPlain(ctx, base))
  {
    DrawToSides(__imp__sub_82641CB8, ctx, base);
  }
  else
  {
    __imp__sub_82641CB8(ctx, base);
  }
}

// FCanvas::DrawMaterialTile, the same arguments.
REX_HOOK_RAW(sub_82641E08)
{
  if (t_hud_tile && DrawingWideFrame() && DrawsToFrame(base, ctx.r3.u32))
  {
    DrawToSides(__imp__sub_82641E08, ctx, base);
  }
  else
  {
    __imp__sub_82641E08(ctx, base);
  }
}

// UCanvas::DrawTile and DrawMaterialTile: the HUD's, not the menus'.
REX_HOOK_RAW(sub_82642940)
{
  const HudTile hud;
  __imp__sub_82642940(ctx, base);
}

REX_HOOK_RAW(sub_82642AE8)
{
  const HudTile hud;
  __imp__sub_82642AE8(ctx, base);
}
