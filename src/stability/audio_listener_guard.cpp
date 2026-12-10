#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>

#include "common/memory.h"
#include "common/ue3/engine.h"
#include "common/ue3/reflect.h"

REXCVAR_DEFINE_BOOL(ao2_audio_listener_guard, true, "Gameplay",
                    "Clear audio listeners' dead PortalVolume references before garbage collection "
                    "(a stale one crashed the collector)");

REX_EXTERN(__imp__sub_82479CB8);

namespace
{
  using ao2::mem::IsHeapPointer;
  using ao2::mem::LoadU32;

  constexpr uint32_t kClientAudioDevice = 152; // UXenonClient
  constexpr uint32_t kListeners = 136;         // UAudioDevice: TArray<FListener>
  constexpr uint32_t kListenerSize = 52;       // PortalVolume* first
  constexpr uint32_t kMaxListeners = 16;

  uint32_t AudioDevice(const uint8_t *base)
  {
    const uint32_t engine = LoadU32(base, ao2::ue3::kGEngine);
    const uint32_t client =
        IsHeapPointer(engine) ? LoadU32(base, engine + ao2::ue3::kEngineClient) : 0;
    const uint32_t audio = IsHeapPointer(client) ? LoadU32(base, client + kClientAudioDevice) : 0;
    return ao2::ue3::IsLiveObject(base, audio) ? audio : 0;
  }

  void ClearDeadVolumes(uint8_t *base)
  {
    const uint32_t audio = AudioDevice(base);
    if (!audio)
    {
      return;
    }
    const uint32_t volume_class = ao2::ue3::FindClass(base, "PortalVolume");
    const uint32_t data = LoadU32(base, audio + kListeners);
    const uint32_t count = LoadU32(base, audio + kListeners + 4);
    for (uint32_t i = 0; IsHeapPointer(data) && i < count && i < kMaxListeners; ++i)
    {
      const uint32_t at = data + i * kListenerSize;
      const uint32_t volume = LoadU32(base, at);
      if (!volume || (ao2::ue3::IsLiveObject(base, volume) &&
                      (!volume_class || ao2::ue3::IsA(base, volume, volume_class))))
      {
        continue;
      }
      ao2::mem::StoreU32(base, at, 0);
      REXLOG_WARN("audio listener {} of {}: dead PortalVolume {:08X} cleared", i, count, volume);
    }
  }
} // namespace

// The collector's reachability analysis, once per CollectGarbage (sub_82466F40).
REX_HOOK_RAW(sub_82479CB8)
{
  if (REXCVAR_GET(ao2_audio_listener_guard))
  {
    ClearDeadVolumes(base);
  }
  __imp__sub_82479CB8(ctx, base);
}
