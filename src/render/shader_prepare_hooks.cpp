#include <cstring>

#include <rex/graphics/title_shader.h>

#include "common/memory.h"

REX_EXTERN(__imp__sub_82A49880);
REX_EXTERN(__imp__sub_82A49688);
REX_EXTERN(__imp__sub_82A4B138);

namespace {

// The engine creates the pixel shaders of all that a material may be drawn with (its light maps,
// lights, shadows), and draws with about one in ten.
constexpr bool kPixelShadersDrawnSoon = false;

} // namespace

// XGSetVertexShader(shader, microcode): the engine's own shader resources, and every vertex shader
// of Direct3D.
REX_HOOK_RAW(sub_82A49880) {
  rex::graphics::title::OnShaderInitialized(false, ctx.r3.u32, ctx.r4.u32);
  __imp__sub_82A49880(ctx, base);
}

// XGSetPixelShader(shader, microcode): the engine's own shader resources.
REX_HOOK_RAW(sub_82A49688) {
  rex::graphics::title::OnShaderInitialized(true, ctx.r3.u32, ctx.r4.u32, kPixelShadersDrawnSoon);
  __imp__sub_82A49688(ctx, base);
}

// CreatePixelShader(container) has its own inlined copy of XGSetPixelShader, so
// the hook above never sees its shaders.
REX_HOOK_RAW(sub_82A4B138) {
  constexpr uint32_t kHeaderSize = 4; // The microcode is after the header.
  const uint32_t container = ctx.r3.u32;
  rex::graphics::title::OnShaderCreated(
      container, container + ao2::mem::LoadU32(base, container + kHeaderSize),
      kPixelShadersDrawnSoon);
  __imp__sub_82A4B138(ctx, base);
}

// The movie player's GameThreadStopMovie(player), called for the loading screens (LoadingCoin.bik
// and the like) when the game is ready to go on: they stay until the shaders of the level are
// compiled. The rendering thread keeps drawing the movie meanwhile.
REX_EXTERN(__imp__sub_824BE890);
REX_HOOK_RAW(sub_824BE890) {
  constexpr uint32_t kMovieName = 40, kMoviePlaying = 88;
  constexpr char kLoadingScreen[] = "LoadingCoin";
  const uint32_t player = ctx.r3.u32;
  const uint32_t name = ao2::mem::LoadU32(base, player + kMovieName);
  if (ao2::mem::LoadU32(base, player + kMoviePlaying) && name &&
      !std::strncmp(reinterpret_cast<const char *>(base + name), kLoadingScreen,
                    sizeof(kLoadingScreen) - 1)) {
    rex::graphics::title::AwaitShadersOfLoading();
  }
  __imp__sub_824BE890(ctx, base);
}
