#include <rex/graphics/title_shader.h>

// XGSetVertexShader and XGSetPixelShader: the engine's own shader resources,
// and every vertex shader of Direct3D.
REX_TITLE_SHADER_HOOKS(sub_82A49880, sub_82A49688)

// CreatePixelShader(container) has its own inlined copy of XGSetPixelShader, so
// the hook above never sees its shaders.
REX_EXTERN(__imp__sub_82A4B138);
REX_HOOK_RAW(sub_82A4B138) {
  rex::graphics::title::OnShaderCreated(ctx.r3.u32);
  __imp__sub_82A4B138(ctx, base);
}
