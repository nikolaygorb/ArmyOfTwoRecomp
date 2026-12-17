#include <cmath>

#include <rex/hook.h>

#include "common/guest_call.h"
#include "common/memory.h"
#include "render/aspect/frame_aspect.h"
#include "render/aspect/frame_canvas.h"

REX_EXTERN(__imp__sub_824B35D8);
REX_EXTERN(__imp__sub_8262EF30);
REX_EXTERN(__imp__sub_8260E468);

namespace
{
  constexpr uint32_t kMovieViewport = 8;
  constexpr uint32_t kViewportSizeX = 4; // vtable

  thread_local double t_movie_frame_width = 0.0;
} // namespace

// Full-screen movies and loading screens (r3 = player): the frame around them is
// cleared to black by the game.
REX_HOOK_RAW(sub_824B35D8)
{
  if (ao2::render::aspect::IsWide())
  {
    const uint32_t viewport = ao2::mem::LoadU32(base, ctx.r3.u32 + kMovieViewport);
    t_movie_frame_width = ao2::call::Virtual(ctx, base, viewport, kViewportSizeX);
  }
  __imp__sub_824B35D8(ctx, base);
  t_movie_frame_width = 0.0;
}

// FCanvas::FCanvas(r3 = canvas): the loading screen's tip and one way to draw
// the movie.
REX_HOOK_RAW(sub_8262EF30)
{
  using namespace ao2::render::aspect;
  const uint32_t canvas = ctx.r3.u32;
  __imp__sub_8262EF30(ctx, base);
  if (t_movie_frame_width > 0.0)
  {
    NarrowToDesign(base, BaseTransform(base, canvas));
  }
}

// Bink blit in pixels (f1 = x, r5 = width): the movie and the loading icon.
REX_HOOK_RAW(sub_8260E468)
{
  if (t_movie_frame_width > 0.0)
  {
    const double share = ao2::render::aspect::DesignShare();
    const double centre = t_movie_frame_width * 0.5;
    ctx.f1.f64 = double(float(centre + (ctx.f1.f64 - centre) * share));
    ctx.r5.u64 = uint32_t(std::lround(double(ctx.r5.u32) * share));
  }
  __imp__sub_8260E468(ctx, base);
}
