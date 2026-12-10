#include <vector>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "common/guest_call.h"
#include "common/memory.h"
#include "common/pad_poll.h"
#include "common/ue3/engine.h"
#include "common/ue3/reflect.h"
#include "ui/menu_state.h"

REXCVAR_DEFINE_BOOL(ao2_ui_blur_fix, true, "Gameplay",
                    "Turn off a menu blur left on after the message box that set it was closed")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

namespace
{
  using ao2::mem::IsHeapPointer;
  using ao2::mem::LoadU32;

  constexpr uint32_t kOverlayBlur = 0x8235F800; // native (r4 = enabled, r5 = draw group)
  constexpr uint32_t kHudClass = 0x830E1414;    // AO2HUD::StaticClass(), cached by its cast
  constexpr uint32_t kControllerHud = 884;      // PlayerController.myHUD
  constexpr uint32_t kHudFlags = 1808;
  constexpr uint32_t kHudBlur = 0x04000000;
  constexpr uint32_t kMaxPlayers = 4;
  constexpr uint32_t kCheckFrames = 30;

  bool AnyHudBlurs(const uint8_t *base)
  {
    const uint32_t hud_class = LoadU32(base, kHudClass);
    const uint32_t engine = LoadU32(base, ao2::ue3::kGEngine);
    const uint32_t players = engine ? LoadU32(base, engine + ao2::ue3::kEngineGamePlayers) : 0;
    const uint32_t count = engine ? LoadU32(base, engine + ao2::ue3::kEngineGamePlayers + 4) : 0;
    for (uint32_t i = 0; IsHeapPointer(players) && hud_class && i < count && i < kMaxPlayers; ++i)
    {
      const uint32_t player = LoadU32(base, players + i * 4);
      const uint32_t controller =
          IsHeapPointer(player) ? LoadU32(base, player + ao2::ue3::kLocalPlayerActor) : 0;
      const uint32_t hud = IsHeapPointer(controller) ? LoadU32(base, controller + kControllerHud) : 0;
      if (ao2::ue3::IsA(base, hud, hud_class) && (LoadU32(base, hud + kHudFlags) & kHudBlur))
      {
        return true;
      }
    }
    return false;
  }

  // True as well when the scenes cannot be read: the blur is then left alone.
  bool BlurringBoxOpen(const uint8_t *base)
  {
    const uint32_t box_class = ao2::ue3::FindClass(base, "UIScene_Confirmation");
    const ao2::ue3::Field blur = ao2::ue3::FindField(base, "UIScene_Confirmation", "bShouldBlur");
    std::vector<uint32_t> scenes;
    if (!box_class || !blur.IsBool() || !ao2::ui::ActiveScenes(base, scenes))
    {
      return true;
    }
    for (const uint32_t scene : scenes)
    {
      if (ao2::ue3::IsA(base, scene, box_class) && ao2::ue3::ReadBool(base, scene, blur))
      {
        return true;
      }
    }
    return false;
  }

  void Tick(PPCContext &ctx, uint8_t *base)
  {
    static uint32_t frames = 0;
    if (++frames < kCheckFrames || !REXCVAR_GET(ao2_ui_blur_fix))
    {
      return;
    }
    frames = 0;
    if (!AnyHudBlurs(base) || BlurringBoxOpen(base))
    {
      return;
    }
    REXLOG_INFO("UI: the menu blur is on with no message box that blurs open: off");
    ao2::call::Function(ctx, base, kOverlayBlur, {0, 0, 0});
  }

  const ao2::pad_poll::Registration kTick{&Tick};
} // namespace
