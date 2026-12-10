#include "game_cvars.h"

REXCVAR_DEFINE_STRING(graphics_backend, "any", "GPU",
                      "Graphics API backend: any, d3d11 (experimental), d3d12, vulkan")
    .allowed({"any", "d3d11", "d3d12", "vulkan"});

REXCVAR_DEFINE_INT32(ao2_fps_unlock, 0, "Gameplay",
                     "Frame-rate cap: 0 = the console's 30 FPS, otherwise the game is unlocked up "
                     "to this many FPS (30-1000; game speed stays right with ao2_frame_time_fix)")
    .range(0, 1000);

REXCVAR_DEFINE_BOOL(ao2_disable_msaa, false, "Gameplay",
                    "Black Shading Fix: disables MSAA");

REXCVAR_DEFINE_BOOL(ao2_anisotropic_16x, false, "Gameplay",
                    "16x Anisotropic Filtering");

REXCVAR_DEFINE_BOOL(dev_debug_runtime, false, "Debug",
                    "Enable runtime debug tools (stub sweep, missing function scan)");
