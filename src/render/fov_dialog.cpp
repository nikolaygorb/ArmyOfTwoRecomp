#include <memory>

#include <imgui.h>

#include <rex/cvar.h>
#include <rex/ui/imgui_dialog.h>
#include <rex/ui/keybinds.h>

#include "render/fov.h"

REXCVAR_DECLARE(double, ao2_fov);
REXCVAR_DECLARE(double, ao2_fov_aim);

namespace
{
  class FovDialog final : public rex::ui::ImGuiDialog
  {
  public:
    explicit FovDialog(rex::ui::ImGuiDrawer *drawer) : ImGuiDialog(drawer) {}

  protected:
    void OnDraw(ImGuiIO & /*io*/) override
    {
      namespace fov = ao2::render::fov;
      ImGui::SetNextWindowSize(ImVec2(480, 230), ImGuiCond_FirstUseEver);
      if (!ImGui::Begin("Field of view##ao2", nullptr, ImGuiWindowFlags_NoCollapse))
      {
        ImGui::End();
        return;
      }

      float degrees = float(REXCVAR_GET(ao2_fov));
      if (ImGui::SliderFloat("Field of view", &degrees, float(fov::kFovMin), float(fov::kFovMax),
                             "%.0f deg", ImGuiSliderFlags_AlwaysClamp))
      {
        REXCVAR_SET(ao2_fov, double(degrees));
      }
      float aim = float(REXCVAR_GET(ao2_fov_aim) * 100.0);
      if (ImGui::SliderFloat("Aim zoom", &aim, 0.0f, 100.0f, "%.0f%%",
                             ImGuiSliderFlags_AlwaysClamp))
      {
        REXCVAR_SET(ao2_fov_aim, double(aim) / 100.0);
      }
      if (ImGui::Button("Reset to original (70 deg, 100%)"))
      {
        REXCVAR_SET(ao2_fov, fov::kGameFov);
        REXCVAR_SET(ao2_fov_aim, 1.0);
      }
      if (const float game = fov::LastGameFov(); game > 1.0f)
      {
        ImGui::Text("Camera: %.1f -> %.1f degrees", game, fov::LastDrawnFov());
      }
      ImGui::TextWrapped("Updates on the next frame; cutscenes, menus and the sniper scope keep "
                         "their framing. To keep these values, use Save to config in the F4 "
                         "Settings overlay.");
      ImGui::End();
    }
  };

  std::unique_ptr<FovDialog> g_dialog;
} // namespace

namespace ao2::render::fov
{
  void Init(rex::ui::ImGuiDrawer *drawer)
  {
    rex::ui::RegisterBind("bind_fov_settings", "F6", "Toggle field of view slider", [drawer] {
      if (g_dialog)
      {
        g_dialog.reset();
      }
      else
      {
        g_dialog = std::make_unique<FovDialog>(drawer);
      }
    });
  }

  bool IsOpen()
  {
    return g_dialog != nullptr;
  }

  void Shutdown()
  {
    rex::ui::UnregisterBind("bind_fov_settings");
    g_dialog.reset();
  }
} // namespace ao2::render::fov
