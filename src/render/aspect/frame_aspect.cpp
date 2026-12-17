#include "render/aspect/frame_aspect.h"

#include <atomic>

#include <rex/logging.h>
#include <rex/ui/display_aspect.h>

#include "common/memory.h"

namespace ao2::render::aspect
{
  namespace
  {
    namespace display = rex::ui::display_aspect;

    constexpr display::Ratio kDesign{16, 9};
    constexpr display::Ratio kWidest{32, 9};

    std::atomic<float> g_design_share{1.0f};
    uint32_t g_generation = 0;
  } // namespace

  float DesignShare() { return g_design_share.load(std::memory_order_relaxed); }

  bool IsWide() { return DesignShare() != 1.0f; }

  void Update()
  {
    if (display::GetGeneration() == g_generation)
    {
      return;
    }
    const display::Request request = display::GetRequest();
    g_generation = request.generation;
    const display::Ratio ratio = display::Clamp(request.ratio, kDesign, kWidest);
    const float share = ratio.valid() ? float(kDesign.value() / ratio.value()) : 1.0f;
    display::SetTitleFrameAspect(ratio);
    if (g_design_share.exchange(share, std::memory_order_relaxed) != share)
    {
      REXLOG_INFO("Aspect ratio: the cameras draw for {:.4f}, HUD and menus for 16:9",
                  kDesign.value() / double(share));
    }
  }

  void NarrowToDesign(uint8_t *base, uint32_t matrix)
  {
    const float share = DesignShare();
    if (share == 1.0f)
    {
      return;
    }
    for (uint32_t row = 0; row < 4; ++row)
    {
      const uint32_t clip_x = matrix + row * 16;
      mem::StoreF32(base, clip_x, mem::LoadF32(base, clip_x) * share);
    }
  }
} // namespace ao2::render::aspect
