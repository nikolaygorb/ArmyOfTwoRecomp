#include "ui/menu_mouse/front_end_quads.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstring>

#include "common/memory.h"
#include "common/ue3/engine.h"
#include "common/ue3/reflect.h"
#include "render/player_view.h"

namespace ao2::ui::menu
{
  namespace
  {
    using mem::IsHeapPointer;
    using mem::LoadF32;
    using mem::LoadU32;
    using Vec3 = render::view::Vec3;
    using Matrix = std::array<double, 16>;

    // A render target, the mesh it is shown on, and that mesh's texture corners
    // (u, v = 0 0 / 1 0 / 0 1) in mesh space, from its vertices in shell.xxx.
    struct Quad
    {
      const char *render_target;
      const char *mesh;
      Vec3 origin, right, down;
    };

    constexpr Vec3 kMainCorner{-94.306, 322.425, 125.782};
    constexpr Vec3 kMainRight{-24.627, 329.066, 124.927};
    constexpr Vec3 kMainDown{-94.763, 319.509, 65.855};
    constexpr Vec3 kSetupCorner{-94.022, 247.131, 123.668};
    constexpr Vec3 kSetupRight{-30.402, 218.208, 127.665};
    constexpr Vec3 kSetupDown{-88.621, 250.770, 64.023};
    constexpr Vec3 kSelectCorner{-99.668, 123.996, 115.933};
    constexpr Vec3 kSelectRight{-18.911, 172.626, 124.460};
    constexpr Vec3 kSelectDown{-90.676, 118.924, 58.138};

    constexpr std::array<Quad, 9> kQuads{{
        {"main_menu_t_rtt", "main_menu_t", kMainCorner, kMainRight, kMainDown},
        {"mission_setup_host_coop_t_rtt", "mission_setup_host_coop_t", kMainCorner, kMainRight, kMainDown},
        {"mission_setup_join_coop_t_rtt", "mission_setup_join_coop_t", kMainCorner, kMainRight, kMainDown},
        {"mission_setup_menu_t_rtt", "mission_setup_menu_t", kSetupCorner, kSetupRight, kSetupDown},
        {"mission_setup_single_t_rtt", "mission_setup_single_t", kSetupCorner, kSetupRight, kSetupDown},
        {"options_menu_t_rtt", "options_menu_t", kSetupCorner, kSetupRight, kSetupDown},
        {"mission_selection_menu_t_rtt", "mission_selection_menu_t", kSelectCorner, kSelectRight, kSelectDown},
        {"weapons_dealer_t_rtt", "menu_weapons_dealer_t", kSelectCorner, kSelectRight, kSelectDown},
        {"weapons_customization_menu_t_rtt", "weapons_customization_menu_t",
         {-93.421, 0.0, 133.745}, {-53.421, 0.0, 133.745}, {-93.421, 0.0, 23.745}},
    }};

    // A little past the quad's edge still counts: the menus' text reaches it.
    constexpr double kEdge = 0.02;
    constexpr auto kRescanDelay = std::chrono::seconds(1);

    struct Fields
    {
      uint32_t component_class = 0;
      int32_t mesh = -1, space_bases = -1, ref_bases_inverse = -1, local_to_world = -1, owner = -1;

      bool Found() const
      {
        return component_class && mesh >= 0 && space_bases >= 0 && ref_bases_inverse >= 0 &&
               local_to_world >= 0 && owner >= 0;
      }
    };

    const Fields &Lookup(const uint8_t *base)
    {
      static Fields f;
      if (!f.Found())
      {
        f.component_class = ue3::FindClass(base, "SkeletalMeshComponent");
        f.mesh = ue3::PropertyOffset(base, "SkeletalMeshComponent", "SkeletalMesh");
        f.space_bases = ue3::PropertyOffset(base, "SkeletalMeshComponent", "SpaceBases");
        f.ref_bases_inverse = ue3::PropertyOffset(base, "SkeletalMesh", "RefBasesInvMatrix");
        f.local_to_world = ue3::PropertyOffset(base, "PrimitiveComponent", "LocalToWorld");
        f.owner = ue3::PropertyOffset(base, "ActorComponent", "Owner");
      }
      return f;
    }

    const Quad *QuadOf(const uint8_t *base, uint32_t render_target)
    {
      const char *name = ue3::NameOf(base, render_target);
      for (const Quad &q : kQuads)
      {
        if (std::strcmp(name, q.render_target) == 0)
        {
          return &q;
        }
      }
      return nullptr;
    }

    bool ShowsMesh(const uint8_t *base, const Fields &f, uint32_t component, const char *mesh)
    {
      if (!ue3::IsLiveObject(base, component) || !ue3::IsA(base, component, f.component_class) ||
          !IsHeapPointer(LoadU32(base, component + uint32_t(f.owner))))
      {
        return false;
      }
      const uint32_t m = LoadU32(base, component + uint32_t(f.mesh));
      return m && std::strcmp(ue3::NameOf(base, m), mesh) == 0;
    }

    // The placed component showing `mesh`, 0 if none; remembered while it lives.
    uint32_t ComponentOf(const uint8_t *base, const Fields &f, const char *mesh)
    {
      using Clock = std::chrono::steady_clock;
      static const char *cached_mesh = nullptr;
      static uint32_t cached = 0;
      static Clock::time_point next_scan{};
      if (cached_mesh == mesh && ShowsMesh(base, f, cached, mesh))
      {
        return cached;
      }
      const auto now = Clock::now();
      if (cached_mesh == mesh && now < next_scan)
      {
        return 0;
      }
      cached_mesh = mesh;
      cached = 0;
      next_scan = now + kRescanDelay;
      const uint32_t objects = LoadU32(base, ue3::kGObjObjects);
      const uint32_t count = LoadU32(base, ue3::kGObjObjects + 4);
      for (uint32_t i = 0; IsHeapPointer(objects) && i < count && !cached; ++i)
      {
        const uint32_t o = LoadU32(base, objects + i * 4);
        if (ShowsMesh(base, f, o, mesh))
        {
          cached = o;
        }
      }
      return cached;
    }

    Matrix LoadMatrix(const uint8_t *base, uint32_t address)
    {
      Matrix m;
      for (uint32_t i = 0; i < 16; ++i)
      {
        m[i] = LoadF32(base, address + i * 4);
      }
      return m;
    }

    // The first matrix of a TArray<FMatrix>, identity if it has none.
    Matrix FirstMatrix(const uint8_t *base, uint32_t array)
    {
      const uint32_t data = LoadU32(base, array);
      if (!IsHeapPointer(data) || LoadU32(base, array + 4) == 0)
      {
        return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
      }
      return LoadMatrix(base, data);
    }

    Vec3 Transform(const Vec3 &p, const Matrix &m)
    {
      Vec3 out;
      for (int c = 0; c < 3; ++c)
      {
        out[c] = p[0] * m[c] + p[1] * m[4 + c] + p[2] * m[8 + c] + m[12 + c];
      }
      return out;
    }

    Vec3 Sub(const Vec3 &a, const Vec3 &b) { return {a[0] - b[0], a[1] - b[1], a[2] - b[2]}; }

    double Det(const Vec3 &a, const Vec3 &b, const Vec3 &c)
    {
      return a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0]) +
             a[2] * (b[0] * c[1] - b[1] * c[0]);
    }
  } // namespace

  bool TexturePoint(const uint8_t *base, uint32_t render_target, double frame_x, double frame_y,
                    double &u, double &v)
  {
    const Fields &f = Lookup(base);
    const Quad *quad = render_target ? QuadOf(base, render_target) : nullptr;
    const uint32_t component = quad && f.Found() ? ComponentOf(base, f, quad->mesh) : 0;
    Vec3 origin, direction;
    if (!component || !render::view::RayThrough(frame_x, frame_y, origin, direction))
    {
      return false;
    }
    // Its one bone as skinned now (InvRefBasis x SpaceBase), then placed.
    const uint32_t mesh = LoadU32(base, component + uint32_t(f.mesh));
    const Matrix inverse_ref = FirstMatrix(base, mesh + uint32_t(f.ref_bases_inverse));
    const Matrix bone = FirstMatrix(base, component + uint32_t(f.space_bases));
    const Matrix place = LoadMatrix(base, component + uint32_t(f.local_to_world));
    auto world = [&](const Vec3 &p) { return Transform(Transform(Transform(p, inverse_ref), bone), place); };
    const Vec3 corner = world(quad->origin);
    const Vec3 right = Sub(world(quad->right), corner);
    const Vec3 down = Sub(world(quad->down), corner);
    // origin + t direction = corner + u right + v down (Cramer's rule).
    const Vec3 to = Sub(origin, corner);
    const Vec3 back{-direction[0], -direction[1], -direction[2]};
    const double det = Det(right, down, back);
    if (std::fabs(det) < 1e-9)
    {
      return false;
    }
    u = Det(to, down, back) / det;
    v = Det(right, to, back) / det;
    const double t = Det(right, down, to) / det;
    return t > 0.0 && u > -kEdge && u < 1.0 + kEdge && v > -kEdge && v < 1.0 + kEdge &&
           std::isfinite(u) && std::isfinite(v);
  }
} // namespace ao2::ui::menu
