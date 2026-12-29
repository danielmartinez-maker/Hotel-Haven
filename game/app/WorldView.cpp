#include "WorldView.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
namespace hh::client {
using namespace hh::renderer;
using namespace hh::game;
namespace {
const Color wood{.55f, .34f, .20f, 1}, cream{.93f, .88f, .76f, 1},
    teal{.13f, .50f, .47f, 1}, gold{.90f, .68f, .30f, 1},
    plaster{.94f, .90f, .81f, 1}, skirting{.60f, .40f, .26f, 1},
    lampShade{1.f, .90f, .62f, 1}, porcelain{.94f, .95f, .93f, 1};
constexpr float pi = 3.14159265f;

void box(RenderScene &s, int floor, float x, float z, float y, float w, float d,
         float h, Color c, RenderCategory category = RenderCategory::Object) {
  BoxRenderItem item;
  item.floorId = floor;
  item.center = {x, static_cast<float>(floor) * 3.2f + y, z};
  item.size = {w, h, d};
  item.color = c;
  item.category = category;
  const auto half = item.size * .5f;
  item.bounds = {item.center - half, item.center + half};
  s.items.push_back(item);
}

Vec3 rotateY(Vec3 point, float radians) {
  const float cosine = std::cos(radians), sine = std::sin(radians);
  return {point.x * cosine + point.z * sine, point.y,
          -point.x * sine + point.z * cosine};
}

bool fittedMesh(RenderScene &scene, int floor, float x, float z, float y,
                float width, float depth, float height,
                const std::optional<WorldAssetVisual> &visual,
                Color tint = {1, 1, 1, 1},
                RenderCategory category = RenderCategory::Object,
                float yawRadians = 0) {
  if (!visual)
    return false;
  const Vec3 localSize = visual->localBounds.max - visual->localBounds.min;
  constexpr float epsilon = 1e-5f;
  if (localSize.x <= epsilon || localSize.y <= epsilon ||
      localSize.z <= epsilon || width <= 0 || depth <= 0 || height <= 0)
    return false;

  MeshRenderItem item;
  item.asset = visual->handle;
  item.floorId = floor;
  item.category = category;
  item.tint = tint;
  item.translucent = visual->translucent || tint.a < .999f;
  item.transform.scale = {width / localSize.x, height / localSize.y,
                          depth / localSize.z};
  item.transform.yawRadians = yawRadians;

  const Vec3 localCenter = (visual->localBounds.min + visual->localBounds.max) * .5f;
  const Vec3 scaledCenter{localCenter.x * item.transform.scale.x,
                          localCenter.y * item.transform.scale.y,
                          localCenter.z * item.transform.scale.z};
  const Vec3 rotatedCenter = rotateY(scaledCenter, yawRadians);
  const Vec3 desiredCenter{x, static_cast<float>(floor) * 3.2f + y, z};
  item.transform.translation = desiredCenter - rotatedCenter;

  const std::array<Vec3, 8> corners{{
      {visual->localBounds.min.x, visual->localBounds.min.y,
       visual->localBounds.min.z},
      {visual->localBounds.min.x, visual->localBounds.min.y,
       visual->localBounds.max.z},
      {visual->localBounds.min.x, visual->localBounds.max.y,
       visual->localBounds.min.z},
      {visual->localBounds.min.x, visual->localBounds.max.y,
       visual->localBounds.max.z},
      {visual->localBounds.max.x, visual->localBounds.min.y,
       visual->localBounds.min.z},
      {visual->localBounds.max.x, visual->localBounds.min.y,
       visual->localBounds.max.z},
      {visual->localBounds.max.x, visual->localBounds.max.y,
       visual->localBounds.min.z},
      {visual->localBounds.max.x, visual->localBounds.max.y,
       visual->localBounds.max.z},
  }};
  Vec3 minimum{1e30f, 1e30f, 1e30f};
  Vec3 maximum{-1e30f, -1e30f, -1e30f};
  for (const Vec3 corner : corners) {
    const Vec3 scaled{corner.x * item.transform.scale.x,
                      corner.y * item.transform.scale.y,
                      corner.z * item.transform.scale.z};
    const Vec3 world = rotateY(scaled, yawRadians) + item.transform.translation;
    minimum.x = std::min(minimum.x, world.x);
    minimum.y = std::min(minimum.y, world.y);
    minimum.z = std::min(minimum.z, world.z);
    maximum.x = std::max(maximum.x, world.x);
    maximum.y = std::max(maximum.y, world.y);
    maximum.z = std::max(maximum.z, world.z);
  }
  item.bounds = {minimum, maximum};
  scene.meshes.push_back(item);
  return true;
}

void plant(RenderScene &s, int f, float x, float z,
           const WorldAssetSet *assets) {
  if (assets && fittedMesh(s, f, x, z, .58f, .75f, .70f, 1.16f,
                           assets->pottedPlant))
    return;
  box(s, f, x, z, .20f, .34f, .34f, .4f, {.70f, .42f, .29f, 1});
  box(s, f, x, z, .68f, .70f, .62f, .60f, {.23f, .42f, .25f, 1});
  box(s, f, x + .1f, z, .96f, .45f, .48f, .4f, {.31f, .51f, .29f, 1});
}

void lamp(RenderScene &s, int f, float x, float z, float y,
          const WorldAssetSet *assets) {
  if (assets && fittedMesh(s, f, x, z, y + .22f, .34f, .34f, .44f,
                           assets->bedsideLamp))
    return;
  box(s, f, x, z, y + .03f, .20f, .20f, .06f, gold);
  box(s, f, x, z, y + .15f, .05f, .05f, .20f, gold);
  box(s, f, x, z, y + .34f, .32f, .32f, .22f, lampShade);
}

// Head against the wall at the low-z side.
void bed(RenderScene &s, int f, float x, float z, Color cover,
         const WorldAssetSet *assets, std::size_t variant) {
  std::optional<WorldAssetVisual> look;
  if (assets) {
    variant %= assets->bedVariants.size() + 1;
    look = variant == 0 ? assets->guestBed
                        : std::optional(assets->bedVariants[variant - 1]);
  }
  // Cooked meshes have their back at high z, so the bed is turned around.
  const bool assetBed =
      fittedMesh(s, f, x, z, .58f, 1.62f, 2.10f, 1.16f, look, {1, 1, 1, 1},
                 RenderCategory::Object, pi);
  if (!assetBed) {
    box(s, f, x, z, .28f, 1.5f, 2.1f, .38f, wood);
    box(s, f, x, z, .52f, 1.46f, 2.0f, .23f, cream);
    box(s, f, x, z - .72f, .72f, 1.24f, .42f, .17f,
        {.99f, .97f, .88f, 1});
    box(s, f, x, z - 1.05f, .67f, 1.62f, .13f, 1.0f, wood);
    box(s, f, x, z + .56f, .50f, 1.66f, .84f, .34f, cover);
  }
  const bool assetNightstand =
      assets && fittedMesh(s, f, x + 1.16f, z - .72f, .29f, .50f, .46f, .58f,
                           assets->nightstand, {1, 1, 1, 1},
                           RenderCategory::Object, pi);
  if (!assetNightstand)
    box(s, f, x + 1.16f, z - .72f, .29f, .50f, .46f, .58f, wood);
  lamp(s, f, x + 1.16f, z - .72f, .58f, assets);
}

// Places parts of one piece of furniture relative to its centre, turned
// clockwise as seen from above. Offsets and sizes are for the unturned piece.
struct Fixture {
  RenderScene &scene;
  int floor;
  float x, z;
  int turns;
  const WorldAssetSet *assets;
  RenderCategory category{RenderCategory::Object};

  void part(float dx, float dz, float y, float w, float d, float h,
            Color color) const {
    const auto at = rotateY({dx, 0, dz}, yaw());
    if (turns % 2 != 0)
      std::swap(w, d);
    box(scene, floor, x + at.x, z + at.z, y, w, d, h, color, category);
  }
  bool mesh(float y, float w, float d, float h,
            const std::optional<WorldAssetVisual> WorldAssetSet::*visual,
            Color tint = {1, 1, 1, 1}, float dz = 0) const {
    const auto at = rotateY({0, 0, dz}, yaw());
    // Parts have their back at low z; cooked meshes have it at high z.
    return assets && fittedMesh(scene, floor, x + at.x, z + at.z, y, w, d, h,
                                assets->*visual, tint, category, yaw() + pi);
  }
  [[nodiscard]] float yaw() const {
    return -.5f * pi * static_cast<float>(turns);
  }
};

constexpr Color steel{.62f, .67f, .69f, 1},
    glass{.63f, .79f, .77f, .55f};

void furniture(RenderScene &s, const ConstructionObjectView &object,
               const WorldAssetSet *assets) {
  const auto &type = object.typeId;
  const Fixture f{s,
                  object.origin.floor,
                  static_cast<float>(object.origin.x) +
                      static_cast<float>(object.width) * .5f,
                  static_cast<float>(object.origin.y) +
                      static_cast<float>(object.height) * .5f,
                  hh::game::detail::normalizedQuarterTurns(
                      object.rotationQuarterTurns),
                  assets};
  if (type == "double_bed" || type == "single_bed" || type == "guest_bed") {
    // A compact bed lies across its two tiles; the others lie along them.
    Fixture bedding = f;
    if (type == "guest_bed")
      bedding.turns = (bedding.turns + 3) % 4;
    const float w = type == "double_bed" ? 1.75f : .85f;
    if (type == "double_bed" &&
        bedding.mesh(.58f, w, 1.9f, 1.16f, &WorldAssetSet::guestBed))
      return;
    if (type != "double_bed" &&
        bedding.mesh(.55f, .92f, 1.9f, 1.10f, &WorldAssetSet::singleBed))
      return;
    bedding.part(0, .02f, .22f, w, 1.86f, .34f, wood);
    bedding.part(0, .04f, .48f, w - .06f, 1.80f, .20f, cream);
    bedding.part(0, .35f, .59f, w - .02f, 1.15f, .10f, teal);
    bedding.part(0, -.62f, .64f, w - .22f, .36f, .14f, {.99f, .97f, .88f, 1});
    bedding.part(0, -.92f, .55f, w, .10f, 1.0f, wood);
  } else if (type == "nightstand") {
    if (!f.mesh(.32f, .6f, .6f, .64f, &WorldAssetSet::nightstand))
      f.part(0, 0, .32f, .6f, .6f, .64f, wood);
  } else if (type == "toilet") {
    if (!f.mesh(.42f, .56f, .74f, .84f, &WorldAssetSet::bathroomToilet)) {
      f.part(0, .08f, .24f, .46f, .56f, .42f, porcelain);
      f.part(0, -.34f, .62f, .5f, .2f, .5f, porcelain);
    }
  } else if (type == "sink") {
    if (!f.mesh(.59f, .8f, .6f, 1.18f, &WorldAssetSet::bathroomVanity)) {
      f.part(0, -.1f, .42f, .7f, .5f, .84f, wood);
      f.part(0, -.1f, .88f, .8f, .6f, .10f, porcelain);
    }
  } else if (type == "shower") {
    f.part(0, 0, .08f, .94f, .94f, .10f, porcelain);
    if (!f.mesh(1.f, .92f, .08f, 1.8f, &WorldAssetSet::showerGlass, glass))
      f.part(0, .44f, 1.f, .92f, .05f, 1.8f, glass);
    f.part(0, -.42f, 1.1f, .06f, .06f, 2.f, steel);
    f.part(0, -.30f, 2.05f, .26f, .26f, .06f, steel);
  } else if (type == "bath") {
    if (f.mesh(.38f, 1.8f, .84f, .76f, &WorldAssetSet::bathtub))
      return;
    f.part(0, 0, .30f, 1.8f, .84f, .5f, porcelain);
    f.part(0, 0, .56f, 1.56f, .62f, .04f, {.55f, .78f, .84f, 1});
    f.part(-.82f, 0, .72f, .06f, .10f, .3f, steel);
  } else if (type == "light") {
    if (f.mesh(.86f, .52f, .52f, 1.72f, &WorldAssetSet::floorLamp))
      return;
    f.part(0, 0, .05f, .32f, .32f, .06f, steel);
    f.part(0, 0, .75f, .05f, .05f, 1.4f, steel);
    f.part(0, 0, 1.5f, .40f, .40f, .32f, gold);
  } else if (type == "desk") {
    if (!f.mesh(.40f, 1.7f, .7f, .80f, &WorldAssetSet::guestDesk)) {
      f.part(0, 0, .76f, 1.7f, .7f, .08f, wood);
      f.part(-.75f, 0, .38f, .10f, .6f, .70f, wood);
      f.part(.75f, 0, .38f, .10f, .6f, .70f, wood);
    }
  } else if (type == "chair") {
    if (f.mesh(.54f, .54f, .56f, 1.08f, &WorldAssetSet::chair))
      return;
    f.part(0, 0, .25f, .48f, .48f, .46f, teal);
    f.part(0, -.22f, .70f, .48f, .08f, .5f, teal);
  } else if (type == "plant") {
    plant(s, f.floor, f.x, f.z, assets);
  } else if (type.ends_with("_elevator")) {
    f.part(0, 0, 1.2f, .94f, .94f, 2.4f, steel);
    if (!f.mesh(1.18f, .96f, .16f, 2.36f,
                type == "service_elevator" ? &WorldAssetSet::serviceElevator
                                           : &WorldAssetSet::passengerElevator,
                {1, 1, 1, 1}, .44f))
      f.part(0, .46f, 1.f, .60f, .06f, 2.f, {.30f, .34f, .37f, 1});
  } else if (type.ends_with("_source")) {
    if (type == "power_source"
            ? f.mesh(.42f, .92f, .62f, .84f, &WorldAssetSet::generator)
            : f.mesh(.75f, .62f, .62f, 1.5f, &WorldAssetSet::waterTank))
      return;
    f.part(0, 0, .6f, .8f, .8f, 1.2f,
           type == "power_source" ? gold : Color{.27f, .62f, .70f, 1});
  } else {
    // Wall fittings: sconces, alarms and cameras.
    if (type == "wall_sconce" &&
        f.mesh(1.7f, .20f, .20f, .60f, &WorldAssetSet::wallSconce))
      return;
    if (type == "security_camera" &&
        f.mesh(2.1f, .24f, .46f, .38f, &WorldAssetSet::securityCamera))
      return;
    f.part(0, 0, 1.7f, .28f, .28f, .28f,
           type == "fire_alarm" ? Color{.82f, .23f, .20f, 1} : gold);
  }
}

// Both ends of an edge run slightly past the tile so corners close up.
void thinWall(RenderScene &s, const ConstructionEdgeView &view, Color wall,
              Color trim, RenderCategory category) {
  const auto &edge = view.edge;
  const bool horizontal = edge.axis == EdgeAxis::Horizontal;
  const float x = static_cast<float>(edge.x) + (horizontal ? .5f : 0.f),
              z = static_cast<float>(edge.y) + (horizontal ? 0.f : .5f);
  const auto part = [&](float along, float length, float thick, float y,
                        float h, Color color, RenderCategory kind) {
    box(s, edge.floor, x + (horizontal ? along : 0.f),
        z + (horizontal ? 0.f : along), y, horizontal ? length : thick,
        horizontal ? thick : length, h, color, kind);
  };
  if (view.kind == EdgeKind::Wall) {
    part(0, 1.12f, .12f, 1.3f, 2.6f, wall, category);
    part(0, 1.12f, .16f, .12f, .15f, trim,
         category == RenderCategory::Wall ? RenderCategory::Object : category);
  } else if (view.kind == EdgeKind::Door) {
    part(-.47f, .12f, .18f, 1.f, 2.f, trim, category);
    part(.47f, .12f, .18f, 1.f, 2.f, trim, category);
    part(0, 1.06f, .18f, 2.06f, .12f, trim, category);
    part(0, .82f, .22f, .03f, .06f, gold,
         category == RenderCategory::Wall ? RenderCategory::Object : category);
  } else {
    part(0, 1.12f, .20f, 1.3f, 2.6f, wall, category);
  }
}

// Everything outside the buildable map: lawn, street and planting. The street
// runs past the entrance side so arrivals have somewhere to come from.
void grounds(RenderScene &s, const SimulationView &view,
             const WorldAssetSet *assets) {
  const float w = static_cast<float>(view.width),
              d = static_cast<float>(view.height);
  constexpr float reach = 46.f;
  const float spanX = w + reach * 2, spanZ = d + reach * 2;
  box(s, 0, w * .5f, d * .5f, -.24f, spanX, spanZ, .25f, {.47f, .67f, .36f, 1},
      RenderCategory::Floor);
  // The plot the hotel may grow into, mown in stripes.
  for (int row = 0; row < view.height; row += 2)
    box(s, 0, w * .5f, static_cast<float>(row) + 1.f, -.11f, w, 2.f, .02f,
        row % 4 == 0 ? Color{.55f, .74f, .41f, 1} : Color{.51f, .70f, .38f, 1},
        RenderCategory::Floor);

  const Color paving{.80f, .78f, .72f, 1}, asphalt{.36f, .38f, .42f, 1},
      kerb{.88f, .87f, .83f, 1}, paint{.96f, .94f, .86f, 1};
  box(s, 0, -3.f, d * .5f, -.08f, 2.4f, spanZ, .08f, paving,
      RenderCategory::Floor);
  box(s, 0, -4.3f, d * .5f, -.06f, .2f, spanZ, .12f, kerb,
      RenderCategory::Floor);
  box(s, 0, -7.4f, d * .5f, -.11f, 6.f, spanZ, .04f, asphalt,
      RenderCategory::Floor);
  box(s, 0, -10.5f, d * .5f, -.06f, .2f, spanZ, .12f, kerb,
      RenderCategory::Floor);
  box(s, 0, -11.6f, d * .5f, -.08f, 2.f, spanZ, .08f, paving,
      RenderCategory::Floor);
  for (float z = -reach + 2; z < d + reach - 2; z += 4)
    box(s, 0, -7.4f, z, -.08f, .16f, 1.8f, .02f, paint, RenderCategory::Floor);
  for (const auto &tile : view.tiles)
    if (tile.kind == TileKind::Entrance && tile.position.floor == 0)
      box(s, 0, static_cast<float>(tile.position.x) * .5f - .95f,
          static_cast<float>(tile.position.y) + .5f, -.07f,
          static_cast<float>(tile.position.x) + 1.9f, 1.6f, .10f, paving,
          RenderCategory::Floor);

  const auto tree = [&](float x, float z, std::uint32_t seed) {
    const float size = 1.f + .12f * static_cast<float>(seed % 5);
    if (assets && fittedMesh(s, 0, x, z, 1.9f * size, 2.6f * size, 2.6f * size,
                             3.8f * size,
                             seed % 3 == 0 ? assets->treeSmall
                                           : assets->treeLarge,
                             {1, 1, 1, 1}, RenderCategory::Object,
                             static_cast<float>(seed % 7)))
      return;
    box(s, 0, x, z, .8f * size, .30f, .30f, 1.7f * size, wood);
    box(s, 0, x, z, 2.4f * size, 2.f * size, 2.f * size, 1.7f * size,
        {.34f, .58f, .28f, 1});
    box(s, 0, x, z, 3.4f * size, 1.3f * size, 1.3f * size, .9f * size,
        {.42f, .66f, .33f, 1});
  };
  std::uint32_t seed = 7;
  for (float z = -14; z < d + 16; z += 6) {
    seed = seed * 1103515245u + 12345u;
    tree(-13.8f, z + static_cast<float>((seed >> 16) % 3), seed >> 16);
  }
  for (float x = 3; x < w + 14; x += 5) {
    seed = seed * 1103515245u + 12345u;
    tree(x, -4.f - static_cast<float>((seed >> 16) % 5), seed >> 16);
    seed = seed * 1103515245u + 12345u;
    tree(x + 2, d + 4.f + static_cast<float>((seed >> 16) % 5), seed >> 16);
  }
  for (float z = 0; z < d; z += 5) {
    seed = seed * 1103515245u + 12345u;
    tree(w + 4.f + static_cast<float>((seed >> 16) % 5), z, seed >> 16);
  }
  const auto hedge = [&](float x, float z, bool alongX) {
    if (!(assets && fittedMesh(s, 0, x, z, .33f, 2.f, .5f, .74f, assets->hedge,
                               {1, 1, 1, 1}, RenderCategory::Object,
                               alongX ? 0.f : .5f * pi)))
      box(s, 0, x, z, .33f, alongX ? 2.f : .5f, alongX ? .5f : 2.f, .74f,
          {.33f, .56f, .28f, 1});
  };
  for (float x = 1; x < w; x += 2) {
    hedge(x, -.8f, true);
    hedge(x, d + .8f, true);
  }
  for (float z = 1; z < d; z += 2)
    hedge(w + .8f, z, false);
  for (float z = -10; z < d + 12; z += 8) {
    if (!(assets && fittedMesh(s, 0, -3.9f, z, 1.6f, .42f, .42f, 3.2f,
                               assets->streetLamp))) {
      box(s, 0, -3.9f, z, 1.5f, .10f, .10f, 3.f, {.22f, .26f, .29f, 1});
      box(s, 0, -3.9f, z, 3.05f, .34f, .34f, .3f, lampShade);
    }
  }
}

// Solid wall tiles are drawn as slim walls along the middle of the tile,
// joined to whichever neighbours continue them.
class TileMap {
public:
  explicit TileMap(const SimulationView &view)
      : width_(view.width), height_(view.height),
        kinds_(static_cast<std::size_t>(std::max(
                   0, view.width * view.height * std::max(1, view.floors))),
               TileKind::Empty) {
    for (const auto &tile : view.tiles)
      if (const auto at = index(tile.position); at < kinds_.size())
        kinds_[at] = tile.kind;
  }
  [[nodiscard]] bool joins(Position at) const {
    const auto where = index(at);
    return where < kinds_.size() && (kinds_[where] == TileKind::Wall ||
                                     kinds_[where] == TileKind::Door);
  }

private:
  [[nodiscard]] std::size_t index(Position at) const {
    if (at.x < 0 || at.y < 0 || at.floor < 0 || at.x >= width_ ||
        at.y >= height_)
      return static_cast<std::size_t>(-1);
    return static_cast<std::size_t>((at.floor * height_ + at.y) * width_ +
                                    at.x);
  }
  int width_, height_;
  std::vector<TileKind> kinds_;
};

void slimWall(RenderScene &s, const TileMap &map, Position at) {
  const auto joins = [&](int dx, int dy) {
    return map.joins({at.floor, at.x + dx, at.y + dy});
  };
  constexpr float half = .13f;
  const float west = joins(-1, 0) ? .5f : half, east = joins(1, 0) ? .5f : half,
              north = joins(0, -1) ? .5f : half,
              south = joins(0, 1) ? .5f : half;
  const float x = static_cast<float>(at.x) + .5f,
              z = static_cast<float>(at.y) + .5f;
  const auto run = [&](float cx, float cz, float w, float d) {
    box(s, at.floor, cx, cz, 1.3f, w, d, 2.6f, plaster, RenderCategory::Wall);
    box(s, at.floor, cx, cz, .14f, w + .05f, d + .05f, .16f, skirting);
  };
  const bool alongX = west + east > 2 * half + .01f,
             alongZ = north + south > 2 * half + .01f;
  if (alongX || !alongZ)
    run(x + (east - west) * .5f, z, west + east, 2 * half);
  if (alongZ)
    run(x, z + (south - north) * .5f, 2 * half, north + south);
}

Color statusColor(RoomStatus st) {
  switch (st) {
  case RoomStatus::VacantReady:
    return {.30f, .68f, .49f, 1};
  case RoomStatus::Occupied:
    return {.27f, .55f, .78f, 1};
  case RoomStatus::Reserved:
    return {.61f, .51f, .76f, 1};
  case RoomStatus::Cleaning:
    return {.80f, .68f, .30f, 1};
  case RoomStatus::VacantDirty:
    return {.84f, .43f, .24f, 1};
  default:
    return {.72f, .24f, .27f, 1};
  }
}

// Which of WorldAssetSet::guests suit each kind of traveller; 30 onwards are
// HH_A781-790. Children only come along with families.
const WorldAssetVisual *guestLook(const std::vector<WorldAssetVisual> &guests,
                                  const PersonView &person, std::size_t seed) {
  if (guests.empty())
    return nullptr;
  constexpr std::array<std::array<std::size_t, 4>, 20> looks{{
      {20, 21, 2, 3},   // BudgetLeisure
      {4, 5, 20, 21},   // Backpacker
      {0, 1, 18, 19},   // BusinessTraveler
      {0, 1, 14, 15},   // ExecutiveBusiness
      {6, 7, 8, 9},     // CoupleLeisure
      {8, 9, 32, 33},   // FamilyLeisure
      {22, 23, 14, 15}, // LuxuryLeisure
      {24, 25, 0, 1},   // ConferenceDelegate
      {2, 3, 12, 13},   // GroupTourTraveler
      {20, 21, 18, 19}, // AirportTransitTraveler
      {34, 35, 6, 7},   // WellnessTraveler
      {14, 15, 22, 23}, // VipCelebrity
      {18, 19, 12, 13}, // CriticReviewer
      {30, 31, 16, 17}, // DigitalNomad
      {18, 19, 24, 25}, // BleisureTraveler
      {18, 19, 28, 29}, // ExtendedStayGuest
      {38, 39, 38, 39}, // AirlineCrew
      {36, 37, 26, 27}, // WeddingGuest
      {12, 13, 6, 7},   // StaycationGuest
      {20, 21, 4, 5},   // SportsTeamTraveler
  }};
  const auto party = static_cast<std::size_t>(std::max(0, person.partyIndex));
  std::size_t index = 0;
  if (person.profile.archetype == GuestArchetype::FamilyLeisure && party >= 2) {
    index = 10 + party % 2;
  } else {
    const auto &options = looks[std::min(
        static_cast<std::size_t>(person.profile.archetype), looks.size() - 1)];
    index = options[((seed >> 9) + party) % options.size()];
  }
  return &guests[index % guests.size()];
}

const WorldAssetVisual *personLook(const WorldAssetSet *assets,
                                   const PersonView &person, std::size_t seed) {
  if (!assets)
    return nullptr;
  if (person.kind == PersonKind::Guest)
    return guestLook(assets->guests, person, seed);
  const auto &team = person.kind == PersonKind::Receptionist
                         ? assets->receptionists
                     : person.kind == PersonKind::Housekeeper
                         ? assets->housekeepers
                         : assets->maintenance;
  return team.empty() ? nullptr : &team[seed % team.size()];
}

Color diagnosticGoodness(float value) {
  const float v = std::clamp(value, 0.0f, 1.0f);
  // Red through amber to green, bright enough to read at any zoom.
  if (v < .5f)
    return {.86f + .22f * v, .26f + .92f * v, .20f + .04f * v, 1};
  const float up = 2 * v - 1;
  return {.97f - .70f * up, .72f, .22f + .20f * up, 1};
}
} // namespace

const RoomView *roomAtTile(const SimulationView &view, Position tile) noexcept {
  for (const auto &room : view.rooms) {
    if (room.floor != tile.floor || tile.x < room.x || tile.y < room.y ||
        tile.x >= room.x + room.width || tile.y >= room.y + room.height)
      continue;
    if (room.prefab || std::find(room.tiles.begin(), room.tiles.end(), tile) !=
                           room.tiles.end())
      return &room;
  }
  return nullptr;
}

void buildWorldScene(RenderScene &s, const SimulationView &snapshot,
                     const WorldViewOptions &c,
                     const WorldAssetSet *assets) {
  s.items.clear();
  s.meshes.clear();
  s.focusTarget.reset();
  s.activeFloor = c.floor;

  const std::size_t estimatedBoxes =
      snapshot.tiles.size() * 2 + snapshot.rooms.size() * 18 +
      snapshot.people.size() * 9 + 64;
  const std::size_t estimatedMeshes =
      snapshot.rooms.size() * 7 + snapshot.tiles.size() / 4 + 32;
  if (s.items.capacity() < estimatedBoxes)
    s.items.reserve(estimatedBoxes);
  if (s.meshes.capacity() < estimatedMeshes)
    s.meshes.reserve(estimatedMeshes);

  std::map<EntityId, int> openTaskCount;
  if (c.overlay == Overlay::OpenTaskDensity) {
    for (const auto &task : snapshot.tasks) {
      if (task.status != TaskStatus::Completed && task.targetId != 0)
        ++openTaskCount[task.targetId];
    }
  }

  // Scenery is presentation only; construction remains inside map bounds.
  grounds(s, snapshot, assets);
  const TileMap map(snapshot);

  for (const auto &t : snapshot.tiles) {
    if (t.kind == TileKind::Empty)
      continue;
    const int f = t.position.floor;
    const float x = static_cast<float>(t.position.x) + .5f,
                z = static_cast<float>(t.position.y) + .5f;
    const float shade = ((t.position.x + t.position.y) % 2 == 0) ? 1.f : .95f;
    box(s, f, x, z, -.015f, 1.f, 1.f, .14f,
        {.89f * shade, .84f * shade, .74f * shade, 1}, RenderCategory::Floor);
    if (t.kind == TileKind::Lobby) {
      const float carpet = shade < 1.f ? .88f : 1.f;
      box(s, f, x, z, .075f, 1.f, .90f, .04f, {.13f, .50f, .47f, 1},
          RenderCategory::Floor);
      box(s, f, x, z, .10f, .46f, .46f, .02f,
          {.20f * carpet, .60f * carpet, .55f * carpet, 1},
          RenderCategory::Floor);
      box(s, f, x, z - .42f, .10f, 1.f, .05f, .02f, gold, RenderCategory::Floor);
      box(s, f, x, z + .42f, .10f, 1.f, .05f, .02f, gold, RenderCategory::Floor);
    } else if (t.kind == TileKind::Wall) {
      slimWall(s, map, t.position);
    } else if (t.kind == TileKind::Door) {
      // The frame follows the wall it sits in.
      const bool alongX = map.joins({f, t.position.x - 1, t.position.y}) ||
                          map.joins({f, t.position.x + 1, t.position.y});
      const auto part = [&](float along, float y, float length, float h,
                            float thick, Color color) {
        box(s, f, x + (alongX ? along : 0.f), z + (alongX ? 0.f : along), y,
            alongX ? length : thick, alongX ? thick : length, h, color);
      };
      part(-.44f, 1.05f, .12f, 2.1f, .30f, wood);
      part(.44f, 1.05f, .12f, 2.1f, .30f, wood);
      part(0, 2.12f, 1.f, .14f, .30f, wood);
    } else if (t.kind == TileKind::FrontDesk) {
      const bool assetDesk = assets &&
          fittedMesh(s, f, x, z, .70f, 1.73f, .83f, 1.40f,
                     assets->receptionDesk);
      if (!assetDesk) {
        box(s, f, x, z, .52f, 1.6f, .75f, 1.04f, teal);
        box(s, f, x, z, 1.08f, 1.73f, .83f, .13f, cream);
        box(s, f, x + .25f, z, 1.33f, .4f, .12f, .36f,
            {.18f, .21f, .22f, 1});
        box(s, f, x - .40f, z, 1.18f, .14f, .14f, .09f, gold);
      }
    } else if (t.kind == TileKind::SupplyCloset) {
      if (assets && fittedMesh(s, f, x, z, .85f, .92f, .50f, 1.7f,
                               assets->linenShelf))
        continue;
      box(s, f, x, z, .8f, .8f, .75f, 1.6f, wood);
      for (int i = 0; i < 3; ++i)
        box(s, f, x, z - .04f, .30f + static_cast<float>(i) * .48f, .70f,
            .66f, .26f, cream);
    } else if (t.kind == TileKind::Entrance) {
      box(s, f, x, z, .05f, .96f, .96f, .05f, teal);
    } else if (t.kind == TileKind::Stairs) {
      const bool assetStair = assets &&
          fittedMesh(s, f, x, z, .48f, .85f, 1.0f, .96f,
                     assets->straightStair);
      if (!assetStair)
        for (int i = 0; i < 5; ++i)
          box(s, f, x, z - .4f + static_cast<float>(i) * .2f,
              .08f + static_cast<float>(i) * .12f, .85f, .2f,
              .15f + static_cast<float>(i) * .24f, cream);
    }
  }

  for (const auto &r : snapshot.rooms) {
    const int f = r.door.floor;
    const float x = static_cast<float>(r.x), z = static_cast<float>(r.y);
    const float w = static_cast<float>(r.width),
                d = static_cast<float>(r.height);
    Color rug{.80f, .62f, .43f, 1};
    if (c.overlay == Overlay::Status)
      rug = statusColor(r.status);
    if (c.overlay == Overlay::Cleanliness)
      rug = diagnosticGoodness(static_cast<float>(r.cleanliness) / 100.0f);
    if (c.overlay == Overlay::Condition)
      rug = diagnosticGoodness(static_cast<float>(r.condition) / 100.0f);
    if (c.overlay == Overlay::OpenTaskDensity) {
      const int count = openTaskCount[r.id];
      const float goodness = 1.0f - std::min(1.0f, static_cast<float>(count) / 4.0f);
      rug = diagnosticGoodness(goodness);
    }
    if (!r.prefab) {
      // Exactly the tiles the walls enclose, whatever their shape; the
      // furniture in it is drawn from what the player really placed.
      const auto inRoom = [&](int tx, int ty) {
        return std::find(r.tiles.begin(), r.tiles.end(),
                         Position{f, tx, ty}) != r.tiles.end();
      };
      const Color outline{.97f, .77f, .33f, .75f};
      const auto border = [&](float bx, float bz, float bw, float bd) {
        box(s, f, bx, bz, .12f, bw, bd, .12f, outline,
            RenderCategory::Selection);
      };
      for (const auto &tile : r.tiles) {
        const float tx = static_cast<float>(tile.x),
                    tz = static_cast<float>(tile.y);
        box(s, f, tx + .5f, tz + .5f, .07f, 1.f, 1.f, .05f, rug,
            RenderCategory::Floor);
        if (r.id != c.selected)
          continue;
        if (!inRoom(tile.x, tile.y - 1)) border(tx + .5f, tz + .12f, 1.f, .1f);
        if (!inRoom(tile.x, tile.y + 1)) border(tx + .5f, tz + .88f, 1.f, .1f);
        if (!inRoom(tile.x - 1, tile.y)) border(tx + .12f, tz + .5f, .1f, 1.f);
        if (!inRoom(tile.x + 1, tile.y)) border(tx + .88f, tz + .5f, .1f, 1.f);
      }
      if (inRoom(r.door.x, r.door.y))
        box(s, f, static_cast<float>(r.door.x) + .5f,
            static_cast<float>(r.door.y) + .5f, .11f, .5f, .5f, .05f,
            statusColor(r.status));
      if (r.id == c.selected)
        s.focusTarget = Vec3{x + w * .5f, static_cast<float>(f) * 3.2f + 1,
                             z + d * .5f};
      continue;
    }
    // Rooms share one plan but not one colour scheme.
    constexpr std::array<Color, 5> covers{{{.13f, .50f, .47f, 1},
                                           {.75f, .36f, .28f, 1},
                                           {.28f, .43f, .66f, 1},
                                           {.86f, .64f, .27f, 1},
                                           {.52f, .40f, .62f, 1}}};
    const Color cover = covers[static_cast<std::size_t>(r.id % covers.size())];
    const float left = x + .66f, right = x + w - .66f, back = z + .66f,
                front = z + d - .66f;
    box(s, f, x + w * .5f, z + d * .5f, .07f, std::max(1.f, w - 1.1f),
        std::max(1.f, d - 1.1f), .05f, rug, RenderCategory::Floor);
    if (c.overlay == Overlay::Natural)
      box(s, f, left + 1.15f, back + 1.75f, .10f, 2.2f, 1.7f, .03f,
          {.96f, .92f, .82f, 1}, RenderCategory::Floor);
    else
      box(s, f, left + 1.15f, back + 1.75f, .10f, 2.2f, 1.7f, .03f, rug,
          RenderCategory::Floor);
    bed(s, f, left + 1.05f, back + 1.12f, cover, assets, r.id);
    if (r.beds > 1 && w >= 8)
      bed(s, f, right - 1.55f, back + 1.12f, cover, assets, r.id);

    // Bathroom fixtures remain presentation-only; room simulation owns baths.
    if (r.baths > 0) {
      box(s, f, right - 1.1f, front - 1.05f, .10f, 2.3f, 2.2f, .04f,
          {.78f, .90f, .90f, 1}, RenderCategory::Floor);
      if (!(assets && fittedMesh(s, f, right - .45f, front - .42f, .52f, .58f,
                                 .76f, .84f, assets->bathroomToilet))) {
        box(s, f, right - .45f, front - .50f, .33f, .46f, .56f, .42f,
            porcelain);
        box(s, f, right - .45f, front - .12f, .70f, .5f, .2f, .5f, porcelain);
      }
      if (!(assets && fittedMesh(s, f, right - 1.45f, front - .30f, .68f, .95f,
                                 .55f, 1.13f, assets->bathroomVanity))) {
        box(s, f, right - 1.45f, front - .30f, .52f, .9f, .5f, .84f, wood);
        box(s, f, right - 1.45f, front - .30f, .98f, .95f, .55f, .09f,
            porcelain);
      }
      if (!(assets && fittedMesh(s, f, right - 2.24f, front - 1.05f, .80f, 2.1f,
                                 .08f, 1.4f, assets->showerGlass,
                                 {1.f, 1.f, 1.f, .62f}, RenderCategory::Object,
                                 .5f * pi)))
        box(s, f, right - 2.24f, front - 1.05f, .80f, .07f, 2.1f, 1.4f, glass);
    }

    const float deskX = left + .85f;
    if (!(assets && fittedMesh(s, f, deskX, front - .32f, .47f, 1.45f, .60f,
                               .80f, assets->guestDesk)))
      box(s, f, deskX, front - .32f, .80f, 1.45f, .56f, .12f, wood);
    if (!(assets && fittedMesh(s, f, deskX, front - .95f, .54f, .50f, .52f,
                               1.08f, assets->chair, {1, 1, 1, 1},
                               RenderCategory::Object, pi))) {
      box(s, f, deskX, front - .95f, .32f, .46f, .46f, .44f, cover);
      box(s, f, deskX, front - 1.15f, .74f, .46f, .07f, .46f, cover);
    }
    plant(s, f, right - .40f, back + .40f, assets);
    box(s, f, static_cast<float>(r.door.x) + .5f,
        static_cast<float>(r.door.y) + .5f, .05f, .7f, .7f, .09f,
        statusColor(r.status));
    if (r.id == c.selected) {
      const Color selected{.97f, .77f, .33f, .75f};
      box(s, f, x + w * .5f, z, .12f, w, .10f, .12f, selected,
          RenderCategory::Selection);
      box(s, f, x + w * .5f, z + d, .12f, w, .10f, .12f, selected,
          RenderCategory::Selection);
      box(s, f, x, z + d * .5f, .12f, .10f, d, .12f, selected,
          RenderCategory::Selection);
      box(s, f, x + w, z + d * .5f, .12f, .10f, d, .12f, selected,
          RenderCategory::Selection);
      s.focusTarget =
          Vec3{x + w * .5f, static_cast<float>(f) * 3.2f + 1, z + d * .5f};
    }
  }

  if (c.construction) {
    for (const auto &edge : c.construction->edges)
      thinWall(s, edge, plaster, skirting, RenderCategory::Wall);
    for (const auto &object : c.construction->objects)
      furniture(s, object, assets);
  }

  for (const auto &p : snapshot.people) {
    if (p.state == PersonState::CheckedOut || p.state == PersonState::OffDuty)
      continue;
    const int f = p.position.floor;
    // People who travel together share a tile; stand them side by side.
    constexpr std::array<std::array<float, 2>, 4> partySpots{
        {{0, 0}, {.30f, -.30f}, {-.30f, .30f}, {.30f, .30f}}};
    const auto &spot =
        partySpots[static_cast<std::size_t>(std::clamp(p.partyIndex, 0, 3))];
    const float x = static_cast<float>(p.position.x) + .5f + spot[0],
                z = static_cast<float>(p.position.y) + .5f + spot[1];
    // Stable per person, so somebody looks the same for their whole stay.
    constexpr std::array<Color, 5> skins{{{.96f, .78f, .64f, 1},
                                          {.86f, .65f, .48f, 1},
                                          {.72f, .50f, .35f, 1},
                                          {.52f, .34f, .24f, 1},
                                          {.38f, .25f, .18f, 1}}};
    constexpr std::array<Color, 5> hairs{{{.16f, .12f, .11f, 1},
                                          {.36f, .22f, .14f, 1},
                                          {.84f, .64f, .32f, 1},
                                          {.62f, .28f, .14f, 1},
                                          {.72f, .71f, .69f, 1}}};
    constexpr std::array<Color, 7> outfits{{{.90f, .42f, .32f, 1},
                                            {.30f, .52f, .80f, 1},
                                            {.95f, .74f, .30f, 1},
                                            {.42f, .66f, .42f, 1},
                                            {.62f, .44f, .72f, 1},
                                            {.94f, .92f, .86f, 1},
                                            {.92f, .56f, .64f, 1}}};
    constexpr std::array<Color, 4> trousers{{{.22f, .28f, .40f, 1},
                                             {.35f, .30f, .27f, 1},
                                             {.68f, .60f, .46f, 1},
                                             {.20f, .22f, .25f, 1}}};
    const auto look = static_cast<std::size_t>(p.id) * 2654435761u >> 4;
    const Color skin = skins[look % skins.size()],
                hair = hairs[look / 5 % hairs.size()];
    Color legs = trousers[look / 25 % trousers.size()];
    Color shirt = outfits[look / 100 % outfits.size()];
    Color cap = hair;
    if (p.kind != PersonKind::Guest) {
      // Uniforms: one strong colour per job.
      shirt = teal;
      legs = {.16f, .22f, .26f, 1};
      if (p.kind == PersonKind::Housekeeper)
        shirt = {.66f, .60f, .88f, 1};
      if (p.kind == PersonKind::Maintenance) {
        shirt = {.95f, .60f, .18f, 1};
        cap = {.98f, .80f, .24f, 1};
      }
    }
    std::optional<Color> diagnosis;
    if (c.overlay == Overlay::GuestSatisfaction && p.kind == PersonKind::Guest)
      diagnosis = diagnosticGoodness(static_cast<float>(p.satisfaction) / 100.0f);
    if (c.overlay == Overlay::StaffUtilization && p.kind != PersonKind::Guest) {
      const bool active = p.state == PersonState::Working ||
                          p.state == PersonState::Traveling;
      diagnosis = diagnosticGoodness(active ? 1.0f : 0.0f);
    }
    if (c.overlay == Overlay::QueueWait) {
      const float pressure = std::min(1.0f, static_cast<float>(p.queueWaitSeconds) / 300.0f);
      diagnosis = diagnosticGoodness(1.0f - pressure);
    }
    if (diagnosis)
      shirt = *diagnosis;
    const float stride =
        !c.reducedMotion && p.state == PersonState::Traveling
            ? .10f *
                  std::sin(static_cast<float>(snapshot.elapsedSeconds % 100) *
                               1.2f +
                           static_cast<float>(p.id % 11))
            : 0;
    // Unhappy guests are visible without opening an overlay.
    const auto satisfactionMarker = [&](float y) {
      if (p.satisfaction < 45)
        box(s, f, x, z, y, .20f, .20f, .20f,
            p.satisfaction < 25 ? Color{.90f, .22f, .18f, 1}
                                : Color{.98f, .66f, .16f, 1});
    };
    if (const auto *model = personLook(assets, p, look)) {
      const Vec3 size = model->localBounds.max - model->localBounds.min;
      // Walkers look where they are going and bounce along; others face the camera.
      const auto dx = static_cast<float>(p.destination.x - p.position.x),
                 dz = static_cast<float>(p.destination.y - p.position.y);
      const bool walking = p.state == PersonState::Traveling &&
                           p.destination.floor == f && (dx != 0 || dz != 0);
      if (fittedMesh(s, f, x, z, size.y * .5f + std::abs(stride) * .8f, size.x,
                     size.z, size.y, *model, {1, 1, 1, 1},
                     RenderCategory::Object,
                     walking ? std::atan2(-dx, -dz) : -.25f * pi)) {
        if (diagnosis) {
          // A coloured mat and marker keep the person recognisable.
          box(s, f, x, z, .15f, .84f, .84f, .08f, *diagnosis);
          box(s, f, x, z, size.y + .28f, .28f, .28f, .28f, *diagnosis);
        }
        if (p.kind != PersonKind::Guest)
          continue;
        if (p.state == PersonState::Traveling ||
            p.state == PersonState::Waiting)
          fittedMesh(s, f, x + .52f, z + .10f, .34f, .42f, .26f, .68f,
                     assets->suitcase);
        if (!diagnosis)
          satisfactionMarker(size.y + .22f);
        continue;
      }
    }
    box(s, f, x - .11f, z + stride, .34f, .17f, .20f, .50f, legs);
    box(s, f, x + .11f, z - stride, .34f, .17f, .20f, .50f, legs);
    box(s, f, x, z, .84f, .44f, .28f, .54f, shirt);
    box(s, f, x - .29f, z - stride * .7f, .82f, .13f, .17f, .46f, shirt);
    box(s, f, x + .29f, z + stride * .7f, .82f, .13f, .17f, .46f, shirt);
    box(s, f, x - .29f, z - stride * .7f, .55f, .12f, .15f, .10f, skin);
    box(s, f, x + .29f, z + stride * .7f, .55f, .12f, .15f, .10f, skin);
    box(s, f, x, z, 1.30f, .36f, .34f, .38f, skin);
    box(s, f, x, z, 1.52f, .40f, .38f, .14f, cap);
    if (p.kind == PersonKind::Guest) {
      box(s, f, x, z + .15f, 1.36f, .40f, .10f, .30f, hair);
      if (p.state == PersonState::Traveling || p.state == PersonState::Waiting)
        box(s, f, x + .47f, z + .10f, .36f, .18f, .32f, .46f,
            outfits[look / 700 % outfits.size()]);
      satisfactionMarker(1.95f);
    } else {
      box(s, f, x, z - .15f, .84f, .20f, .03f, .40f, {.98f, .96f, .90f, 1});
    }
  }

  if (c.ghost && c.showPreview &&
      (!c.ghost->edges.empty() || !c.ghost->placements.empty())) {
    const Color tint = c.previewValid ? Color{.40f, .82f, .67f, .45f}
                                      : Color{.88f, .24f, .19f, .55f};
    for (const auto &edge : c.ghost->edges)
      thinWall(s, edge, tint, tint, RenderCategory::Selection);
    for (const auto &placement : c.ghost->placements)
      if (const auto *definition =
              hh::game::detail::constructionDefinition(placement.typeId))
        for (const auto cell :
             hh::game::detail::constructionFootprint(placement, *definition))
          box(s, cell.floor, static_cast<float>(cell.x) + .5f,
              static_cast<float>(cell.y) + .5f, .30f, .96f, .96f, .45f, tint,
              RenderCategory::Selection);
  } else if (c.hoverX >= 0 && c.hoverY >= 0 && c.showPreview) {
    const float size = c.previewSize;
    const float w =
        std::min(size, static_cast<float>(snapshot.width - c.hoverX));
    const float d =
        std::min(size, static_cast<float>(snapshot.height - c.hoverY));
    box(s, c.floor, static_cast<float>(c.hoverX) + w * .5f,
        static_cast<float>(c.hoverY) + d * .5f, .14f, w, d, .12f,
        c.previewValid ? Color{.40f, .82f, .67f, .45f}
                       : Color{.88f, .24f, .19f, .55f},
        RenderCategory::Selection);
  }
}

RenderScene worldScene(const SimulationView &snapshot, const WorldViewOptions &c,
                       const WorldAssetSet *assets) {
  RenderScene scene;
  buildWorldScene(scene, snapshot, c, assets);
  return scene;
}
} // namespace hh::client
