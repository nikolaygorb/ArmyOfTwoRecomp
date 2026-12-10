#include "common/ue3/engine.h"

#include <cstring>

#include "common/guest_call.h"
#include "common/memory.h"

namespace ao2::ue3
{
  using mem::IsHeapPointer;
  using mem::LoadU32;

  const char *NameOf(const uint8_t *base, uint32_t object)
  {
    const uint32_t names = LoadU32(base, kGNames);
    const uint32_t entry =
        names && object ? LoadU32(base, names + LoadU32(base, object + kObjName) * 4) : 0;
    return entry ? reinterpret_cast<const char *>(base + entry + 16) : "";
  }

  bool IsA(const uint8_t *base, uint32_t object, uint32_t cls)
  {
    if (!cls || !mem::IsObjectPointer(object))
    {
      return false;
    }
    uint32_t c = LoadU32(base, object + kObjClass);
    for (int depth = 0; mem::IsObjectPointer(c) && depth < 32;
         ++depth, c = LoadU32(base, c + kStructSuper))
    {
      if (c == cls)
      {
        return true;
      }
    }
    return false;
  }

  bool IsLiveObject(const uint8_t *base, uint32_t object)
  {
    if (!IsHeapPointer(object))
    {
      return false;
    }
    const uint32_t index = LoadU32(base, object + kObjIndex);
    const uint32_t data = LoadU32(base, kGObjObjects);
    const uint32_t count = LoadU32(base, kGObjObjects + 4);
    return IsHeapPointer(data) && index < count && LoadU32(base, data + index * 4) == object;
  }

  uint32_t LocalPlayer(PPCContext &ctx, uint8_t *base, uint32_t controller_id)
  {
    const uint32_t engine = LoadU32(base, kGEngine);
    const uint32_t client = engine ? LoadU32(base, engine + kEngineViewport) : 0;
    if (!client || !LoadU32(base, client))
    {
      return 0;
    }
    return call::Virtual(ctx, base, client, kViewportLocalPlayer, {controller_id});
  }

  uint32_t ControllerOf(PPCContext &ctx, uint8_t *base, uint32_t controller_id)
  {
    const uint32_t player = LocalPlayer(ctx, base, controller_id);
    return player ? LoadU32(base, player + kLocalPlayerActor) : 0;
  }

  bool InShell(const uint8_t *base)
  {
    const uint32_t world = LoadU32(base, kGWorld);
    const uint32_t package = world ? LoadU32(base, world + kObjOuter) : 0;
    return package && std::strcmp(NameOf(base, package), "Shell") == 0;
  }
} // namespace ao2::ue3
