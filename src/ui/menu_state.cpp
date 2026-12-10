#include "ui/menu_state.h"

#include <rex/logging.h>

#include "common/memory.h"
#include "common/ue3/engine.h"
#include "common/ue3/reflect.h"

namespace ao2::ui
{
  namespace
  {
    using mem::IsHeapPointer;
    using mem::LoadU32;

    constexpr uint32_t kMaxScenes = 64;

    struct Offsets
    {
      int32_t ui_controller = -1; // GameViewportClient.UIController
      int32_t scene_client = -1;  // UIInteraction.SceneClient
      int32_t active_scenes = -1; // GameUISceneClient.ActiveScenes

      bool Found() const
      {
        return ui_controller >= 0 && scene_client >= 0 && active_scenes >= 0;
      }
    };

    // Looked up until the UI's classes are loaded (the front end's first frames).
    const Offsets &UiOffsets(const uint8_t *base)
    {
      static Offsets offsets;
      if (!offsets.Found())
      {
        offsets.ui_controller = ue3::PropertyOffset(base, "GameViewportClient", "UIController");
        offsets.scene_client = ue3::PropertyOffset(base, "UIInteraction", "SceneClient");
        offsets.active_scenes = ue3::PropertyOffset(base, "GameUISceneClient", "ActiveScenes");
        if (offsets.Found())
        {
          REXLOG_INFO("UI: UIController +{} SceneClient +{} ActiveScenes +{}",
                      offsets.ui_controller, offsets.scene_client, offsets.active_scenes);
        }
      }
      return offsets;
    }
  } // namespace

  bool ActiveScenes(const uint8_t *base, std::vector<uint32_t> &scenes)
  {
    scenes.clear();
    const Offsets &o = UiOffsets(base);
    if (!o.Found())
    {
      return false;
    }
    const uint32_t engine = LoadU32(base, ue3::kGEngine);
    const uint32_t viewport = engine ? LoadU32(base, engine + ue3::kEngineViewport) : 0;
    const uint32_t controller =
        IsHeapPointer(viewport) ? LoadU32(base, viewport + uint32_t(o.ui_controller)) : 0;
    const uint32_t client =
        IsHeapPointer(controller) ? LoadU32(base, controller + uint32_t(o.scene_client)) : 0;
    if (!IsHeapPointer(client))
    {
      return false;
    }
    const uint32_t data = LoadU32(base, client + uint32_t(o.active_scenes));
    const uint32_t count = LoadU32(base, client + uint32_t(o.active_scenes) + 4);
    for (uint32_t i = 0; IsHeapPointer(data) && i < count && i < kMaxScenes; ++i)
    {
      const uint32_t scene = LoadU32(base, data + i * 4);
      if (IsHeapPointer(scene))
      {
        scenes.push_back(scene);
      }
    }
    return true;
  }
} // namespace ao2::ui
