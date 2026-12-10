#include "ui/cutscene_skip.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <vector>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ui/ui_event.h>
#include <rex/ui/window.h>
#include <rex/ui/window_listener.h>

#include "common/frame_sync.h"
#include "common/guest_call.h"
#include "common/memory.h"
#include "common/pad_poll.h"
#include "common/ue3/engine.h"
#include "common/ue3/reflect.h"

REXCVAR_DEFINE_BOOL(ao2_skip_cutscenes, true, "Gameplay",
                    "Enter, Space or the pad's Start skips the playing cutscene or movie (not in "
                    "network games)")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);
REXCVAR_DEFINE_BOOL(ao2_skip_unskippable, true, "Gameplay",
                    "The skip key also ends cutscenes and movies the game itself does not let skip "
                    "(startup logos, most in-engine cinematics; never the loading screens)")
    .lifecycle(rex::cvar::Lifecycle::kHotReload);

REX_EXTERN(__imp__sub_82A3AD70);

namespace
{
  using ao2::mem::LoadU32;
  using ao2::mem::StoreU32;
  using clock = std::chrono::steady_clock;

  // A press nobody acted on within this time was not meant for a cutscene.
  constexpr auto kRequestLifetime = std::chrono::milliseconds(500);

  // Movie player singleton and its input handler (r3 = player + 4, r6 = key
  // FName, r7 = input event).
  constexpr uint32_t kMoviePlayer = 0x83116734;
  constexpr uint32_t kMovieInputKey = 0x824BE658;
  constexpr uint32_t kMoviePlaying = 88;
  constexpr uint32_t kMovieSkippable = 96;
  constexpr uint32_t kMovieAnyKey = 108;
  constexpr uint32_t kMovieIndex = 124; // -1: none from the startup list
  constexpr uint32_t kMovieKeyIntro = 0x8311F690; // FName the intro movie takes
  constexpr uint32_t kMovieKeyOther = 0x83120AAC; // FName the others take
  constexpr uint32_t kReleased = 1;               // IE_Released

  constexpr uint32_t kLocalPlayerExec = 0x827A3638; // ULocalPlayer::Exec (FExec, cmd, Ar)
  constexpr uint32_t kExecVtableScan = 16;

  constexpr uint32_t kXInputGetState = 0x82A3AD70; // (user, XINPUT_STATE*)
  constexpr uint32_t kButtonsLow = 5;             // XINPUT_STATE: wButtons at +4
  constexpr uint8_t kButtonStart = 0x10;
  constexpr uint16_t kButtonA = 0x1000;
  constexpr uint32_t kMaxUsers = 4;

  std::atomic<int64_t> g_request{0}; // clock ticks of the last key press, 0 = none
  rex::ui::Window *g_window = nullptr;

  void Request()
  {
    g_request.store(clock::now().time_since_epoch().count(), std::memory_order_relaxed);
  }

  bool TakeRequest()
  {
    const int64_t request = g_request.exchange(0, std::memory_order_relaxed);
    return request && clock::now() - clock::time_point(clock::duration(request)) <= kRequestLifetime;
  }

  bool MoviePlaying(const uint8_t *base)
  {
    const uint32_t player = LoadU32(base, kMoviePlayer);
    return player && LoadU32(base, player + kMoviePlaying);
  }

  bool SkipMovie(PPCContext &ctx, uint8_t *base, bool force)
  {
    const uint32_t player = LoadU32(base, kMoviePlayer);
    if (!player || !LoadU32(base, player + kMoviePlaying))
    {
      return false;
    }
    const bool skippable = LoadU32(base, player + kMovieSkippable) != 0;
    // A movie outside the startup list (index -1) the game does not let skip
    // is its own wait (the loading screens): ended early, the game was left
    // loading for good or in a menu with nothing to choose.
    force = force && int32_t(LoadU32(base, player + kMovieIndex)) >= 0;
    if (!skippable && !force)
    {
      return false;
    }
    StoreU32(base, player + kMovieSkippable, 1);
    auto press = [&](uint32_t key) {
      return ao2::call::Function(ctx, base, kMovieInputKey,
                                 {player + 4, 0, 0, ao2::mem::LoadU64(base, key), kReleased});
    };
    uint32_t handled = press(kMovieKeyIntro);
    if (!handled)
    {
      const uint32_t any_key = LoadU32(base, player + kMovieAnyKey);
      StoreU32(base, player + kMovieAnyKey, 1);
      handled = press(kMovieKeyOther);
      StoreU32(base, player + kMovieAnyKey, any_key);
    }
    REXLOG_INFO("cutscene skip: movie {}", handled ? "skipped" : "did not take the key");
    return handled != 0;
  }

  bool InCinematic(PPCContext &ctx, uint8_t *base, uint32_t &local_player)
  {
    local_player = ao2::ue3::LocalPlayer(ctx, base, 0);
    const uint32_t controller =
        local_player ? LoadU32(base, local_player + ao2::ue3::kLocalPlayerActor) : 0;
    const ao2::ue3::Field cinematic =
        ao2::ue3::FindField(base, "PlayerController", "bCinematicMode");
    return controller && ao2::ue3::ReadBool(base, controller, cinematic);
  }

  bool HasExec(const uint8_t *base, uint32_t local_player)
  {
    const uint32_t vtable = LoadU32(base, local_player + ao2::ue3::kLocalPlayerExec);
    for (uint32_t i = 0; vtable && i < kExecVtableScan; ++i)
    {
      if (LoadU32(base, vtable + i * 4) == kLocalPlayerExec)
      {
        return true;
      }
    }
    return false;
  }

  // Playing matinees not marked skippable, marked so.
  std::vector<uint32_t> MarkMatineesSkippable(uint8_t *base)
  {
    std::vector<uint32_t> marked;
    const uint32_t cls = ao2::ue3::FindClass(base, "SeqAct_Interp");
    const ao2::ue3::Field playing = ao2::ue3::FindField(base, "SeqAct_Interp", "bIsPlaying");
    const ao2::ue3::Field skippable = ao2::ue3::FindField(base, "SeqAct_Interp", "bIsSkippable");
    if (!cls || !playing.IsBool() || !skippable.IsBool())
    {
      return marked;
    }
    const uint32_t objects = LoadU32(base, ao2::ue3::kGObjObjects);
    const uint32_t count = LoadU32(base, ao2::ue3::kGObjObjects + 4);
    for (uint32_t i = 0; objects && i < count; ++i)
    {
      const uint32_t object = LoadU32(base, objects + i * 4);
      if (!ao2::ue3::IsA(base, object, cls) || !ao2::ue3::ReadBool(base, object, playing) ||
          ao2::ue3::ReadBool(base, object, skippable))
      {
        continue;
      }
      const uint32_t word = object + uint32_t(skippable.offset);
      StoreU32(base, word, LoadU32(base, word) | skippable.mask);
      marked.push_back(object);
    }
    return marked;
  }

  bool SkipMatinee(PPCContext &ctx, uint8_t *base)
  {
    uint32_t local_player = 0;
    if (!InCinematic(ctx, base, local_player) || !HasExec(base, local_player))
    {
      return false;
    }
    const std::vector<uint32_t> marked =
        REXCVAR_GET(ao2_skip_unskippable) ? MarkMatineesSkippable(base) : std::vector<uint32_t>{};

    // The command text sits above the callee's stack (guest_call.h), ANSI as
    // this build's TCHAR.
    static constexpr char kCommand[] = "CANCELMATINEE";
    const uint32_t text = ao2::call::ScratchStack(ctx) + 512;
    std::memcpy(base + text, kCommand, sizeof(kCommand));
    ao2::call::Function(ctx, base, kLocalPlayerExec,
                        {local_player + ao2::ue3::kLocalPlayerExec, text, 0});

    const ao2::ue3::Field skippable = ao2::ue3::FindField(base, "SeqAct_Interp", "bIsSkippable");
    for (const uint32_t object : marked)
    {
      const uint32_t word = object + uint32_t(skippable.offset);
      StoreU32(base, word, LoadU32(base, word) & ~skippable.mask);
    }
    REXLOG_INFO("cutscene skip: CANCELMATINEE ({} matinees marked skippable)", marked.size());
    return true;
  }

  // A skip key on the main thread: whichever cutscene plays.
  bool Skip(PPCContext &ctx, uint8_t *base)
  {
    if (!REXCVAR_GET(ao2_skip_cutscenes) || ao2::frame_sync::InNetworkGame(base))
    {
      return false;
    }
    const bool force = REXCVAR_GET(ao2_skip_unskippable);
    return SkipMovie(ctx, base, force) || (force && SkipMatinee(ctx, base));
  }

  void OnMainThread(PPCContext &ctx, uint8_t *base)
  {
    if (TakeRequest())
    {
      Skip(ctx, base);
    }
  }

  // The movie and loading loops while the main thread loads.
  void OnOtherThread(PPCContext &ctx, uint8_t *base)
  {
    if (!REXCVAR_GET(ao2_skip_cutscenes) || !MoviePlaying(base) || ao2::frame_sync::InNetworkGame(base))
    {
      return;
    }
    if (TakeRequest())
    {
      SkipMovie(ctx, base, REXCVAR_GET(ao2_skip_unskippable));
      return;
    }
    static std::atomic<uint16_t> last_buttons{0};
    const uint32_t state = ao2::call::ScratchStack(ctx) + 512;
    std::memset(base + state, 0, 16);
    if (ao2::call::Function(ctx, base, kXInputGetState, {0, state}) != 0)
    {
      return;
    }
    const uint16_t buttons = uint16_t(base[state + 4] << 8 | base[state + 5]);
    const uint16_t pressed = buttons & ~last_buttons.exchange(buttons);
    if (pressed & (kButtonA | kButtonStart))
    {
      SkipMovie(ctx, base, false);
    }
  }

  const ao2::pad_poll::Registration kTicks{&OnMainThread, &OnOtherThread};

  class KeyListener final : public rex::ui::WindowInputListener
  {
  public:
    void OnKeyDown(rex::ui::KeyEvent &e) override
    {
      const auto key = e.virtual_key();
      if ((key == rex::ui::VirtualKey::kReturn || key == rex::ui::VirtualKey::kSpace) &&
          !e.prev_state() && g_window && g_window->HasFocus())
      {
        Request();
      }
    }
  };
  KeyListener g_listener;

  // Start pressed while a cutscene plays skips it and is kept from the game
  // until let go (it would open the pause menu).
  std::array<std::atomic<bool>, kMaxUsers> g_start_down{};
  std::array<std::atomic<bool>, kMaxUsers> g_start_taken{};

  void OnPadState(PPCContext &ctx, uint8_t *base, uint32_t user, uint32_t state)
  {
    const bool start = (base[state + kButtonsLow] & kButtonStart) != 0;
    if (!start)
    {
      g_start_down[user] = false;
      g_start_taken[user] = false;
      return;
    }
    if (!g_start_down[user].exchange(true) && ao2::pad_poll::IsMainThread())
    {
      g_start_taken[user] = Skip(ctx, base);
    }
    if (g_start_taken[user])
    {
      base[state + kButtonsLow] &= uint8_t(~kButtonStart);
    }
  }
} // namespace

namespace ao2::ui::skip
{
  void Attach(rex::ui::Window *window)
  {
    if (!window || g_window)
    {
      return;
    }
    g_window = window;
    window->AddInputListener(&g_listener, 0);
  }
} // namespace ao2::ui::skip

// XInputGetState(r3 = user, r4 = XINPUT_STATE*): every pad read of the game.
REX_HOOK_RAW(sub_82A3AD70)
{
  const uint32_t user = ctx.r3.u32;
  const uint32_t state = ctx.r4.u32;
  __imp__sub_82A3AD70(ctx, base);
  if (ctx.r3.u32 == 0 && user < kMaxUsers && state && REXCVAR_GET(ao2_skip_cutscenes))
  {
    OnPadState(ctx, base, user, state);
  }
}
