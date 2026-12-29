#include "WorldView.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
using namespace hh::client;
using namespace hh::renderer;
static void require(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
namespace {
WorldAssetVisual visual(std::uint32_t handle) {
  return WorldAssetVisual{
      AssetHandle{handle}, Aabb{{-0.5f, 0.0f, -0.5f}, {0.5f, 1.0f, 0.5f}}, false};
}
bool containsHandle(const RenderScene &scene, std::uint32_t handle) {
  return std::any_of(scene.meshes.begin(), scene.meshes.end(),
                     [handle](const MeshRenderItem &item) {
                       return item.asset == AssetHandle{handle};
                     });
}
bool sameBoxGeometry(const RenderScene &a, const RenderScene &b) {
  if (a.items.size() != b.items.size())
    return false;
  for (std::size_t index = 0; index < a.items.size(); ++index) {
    const auto &left = a.items[index];
    const auto &right = b.items[index];
    if (left.center.x != right.center.x || left.center.y != right.center.y ||
        left.center.z != right.center.z || left.size.x != right.size.x ||
        left.size.y != right.size.y || left.size.z != right.size.z)
      return false;
  }
  return true;
}

bool hasDifferentDiagnosticColor(const RenderScene &baseline,
                                 const RenderScene &candidate) {
  if (candidate.items.size() != baseline.items.size() ||
      candidate.meshes.size() != baseline.meshes.size())
    return false;
  for (std::size_t i = 0; i < baseline.items.size(); ++i) {
    const auto &a = baseline.items[i].color;
    const auto &b = candidate.items[i].color;
    if (a.r != b.r || a.g != b.g || a.b != b.b || a.a != b.a)
      return true;
  }
  return false;
}
} // namespace
int main() {
  try {
    std::map<std::string, std::uint32_t> expectedIds{
        {"HH_A030", 30},  {"HH_A113", 113}, {"HH_A121", 121},
        {"HH_A126", 126}, {"HH_A166", 166}, {"HH_A169", 169},
        {"HH_A171", 171}, {"HH_A186", 186}, {"HH_A396", 396},
        {"HH_A444", 444}, {"HH_A445", 445}, {"HH_A442", 442},
        {"HH_A434", 434}, {"HH_A111", 111}, {"HH_A129", 129},
        {"HH_A125", 125}, {"HH_A205", 205}, {"HH_A173", 173},
        {"HH_A177", 177}, {"HH_A342", 342}, {"HH_A026", 26},
        {"HH_A028", 28},  {"HH_A745", 745}, {"HH_A744", 744},
        {"HH_A304", 304}, {"HH_A777", 777}, {"HH_A112", 112},
        {"HH_A114", 114}, {"HH_A487", 487}, {"HH_A488", 488},
        {"HH_A495", 495}, {"HH_A496", 496},
    };
    for (std::uint32_t id = 451; id <= 482; ++id)
      expectedIds.emplace("HH_A" + std::to_string(id), id);
    for (std::uint32_t id = 781; id <= 790; ++id)
      expectedIds.emplace("HH_A" + std::to_string(id), id);
    std::vector<std::string> requestedIds;
    const WorldAssetSet resolved = resolveWorldAssets(
        [&](std::string_view id) {
          requestedIds.emplace_back(id);
          const auto found = expectedIds.find(std::string(id));
          if (found == expectedIds.end())
            throw std::runtime_error("unexpected world asset id");
          return visual(found->second);
        });
    require(requestedIds.size() == expectedIds.size(),
            "startup world asset resolver did not resolve each bound asset once");
    require(resolved.straightStair->handle == AssetHandle{30},
            "straight stair startup binding mismatch");
    require(resolved.guestBed->handle == AssetHandle{113},
            "guest bed startup binding mismatch");
    require(resolved.nightstand->handle == AssetHandle{121},
            "nightstand startup binding mismatch");
    require(resolved.guestDesk->handle == AssetHandle{126},
            "guest desk startup binding mismatch");
    require(resolved.bathroomVanity->handle == AssetHandle{166},
            "bathroom vanity startup binding mismatch");
    require(resolved.bathroomToilet->handle == AssetHandle{169},
            "bathroom toilet startup binding mismatch");
    require(resolved.showerGlass->handle == AssetHandle{171},
            "shower startup binding mismatch");
    require(resolved.receptionDesk->handle == AssetHandle{186},
            "reception desk startup binding mismatch");
    require(resolved.pottedPlant->handle == AssetHandle{396},
            "potted plant startup binding mismatch");
    require(resolved.treeSmall->handle == AssetHandle{444} &&
                resolved.treeLarge->handle == AssetHandle{445} &&
                resolved.hedge->handle == AssetHandle{442} &&
                resolved.streetLamp->handle == AssetHandle{434},
            "grounds startup binding mismatch");
    require(resolved.guests.size() == 40 &&
                resolved.guests.front().handle == AssetHandle{451} &&
                resolved.guests[30].handle == AssetHandle{781} &&
                resolved.housekeepers.front().handle == AssetHandle{487} &&
                resolved.maintenance.back().handle == AssetHandle{496},
            "people startup binding mismatch");

    auto game = hh::game::Simulation::tutorial(19);
    const auto before = game.save();
    const auto snapshot = game.view();
    require(!snapshot.rooms.empty(), "starter must contain furnished rooms");

    WorldAssetSet assets;
    assets.straightStair = visual(30);
    assets.guestBed = visual(113);
    assets.nightstand = visual(121);
    assets.guestDesk = visual(126);
    assets.bathroomVanity = visual(166);
    assets.bathroomToilet = visual(169);
    assets.showerGlass = visual(171);
    assets.receptionDesk = visual(186);
    assets.pottedPlant = visual(396);

    WorldViewOptions options;
    options.selected = snapshot.rooms.front().id;
    hh::renderer::RenderScene reusableScene;
    buildWorldScene(reusableScene, snapshot, options, &assets);
    const auto scene = reusableScene;
    require(!scene.meshes.empty(), "world omitted asset-backed furnishing geometry");
    require(containsHandle(scene, 113), "guest bed did not use its asset handle");
    require(containsHandle(scene, 121), "nightstand did not use its asset handle");
    require(containsHandle(scene, 126), "guest desk did not use its asset handle");
    require(containsHandle(scene, 166), "bathroom vanity did not use its asset handle");
    require(containsHandle(scene, 169), "bathroom toilet did not use its asset handle");
    require(containsHandle(scene, 171), "shower glass did not use its asset handle");
    require(containsHandle(scene, 186), "front desk did not use its asset handle");
    require(containsHandle(scene, 396), "potted plants did not use their asset handle");
    require(scene.focusTarget.has_value(), "selected room has no cutaway focus");

    hh::game::SimulationView emptySnapshot;
    emptySnapshot.width = 4;
    emptySnapshot.height = 4;
    emptySnapshot.floors = 1;
    WorldViewOptions emptyOptions;
    buildWorldScene(reusableScene, emptySnapshot, emptyOptions, nullptr);
    require(!reusableScene.focusTarget.has_value(),
            "reused world scene retained stale focus state");
    require(reusableScene.meshes.empty(),
            "reused world scene retained stale mesh geometry");

    for (const auto &item : scene.items) {
      require(std::isfinite(item.center.x) && std::isfinite(item.center.y) &&
                  std::isfinite(item.center.z),
              "non-finite box geometry");
      require(item.size.x > 0 && item.size.y > 0 && item.size.z > 0,
              "non-positive box dimension");
      require(item.bounds.min.x <= item.center.x &&
                  item.bounds.max.x >= item.center.x,
              "invalid box bounds");
    }
    for (const auto &item : scene.meshes) {
      require(std::isfinite(item.transform.translation.x) &&
                  std::isfinite(item.transform.translation.y) &&
                  std::isfinite(item.transform.translation.z),
              "non-finite mesh translation");
      require(item.transform.scale.x > 0 && item.transform.scale.y > 0 &&
                  item.transform.scale.z > 0,
              "non-positive mesh scale");
      require(item.bounds.max.x > item.bounds.min.x &&
                  item.bounds.max.y > item.bounds.min.y &&
                  item.bounds.max.z > item.bounds.min.z,
              "invalid mesh world bounds");
    }

    options.overlay = Overlay::Cleanliness;
    const auto heatmap = worldScene(snapshot, options, &assets);
    require(heatmap.items.size() == scene.items.size(),
            "heatmap changed procedural diagnostic geometry");
    require(heatmap.meshes.size() == scene.meshes.size(),
            "heatmap changed asset-backed physical geometry");
    require(hasDifferentDiagnosticColor(scene, heatmap),
            "cleanliness heatmap has no diagnostic colors");

    // The tutorial starts at 14:00 before its first simulation step, so its
    // staff remain OffDuty and no guest/task samples exist yet. Exercise the
    // renderer seam with explicit snapshot data instead of assuming unavailable
    // authority exists at campaign creation.
    auto diagnosticSnapshot = snapshot;
    hh::game::PersonView guest;
    guest.id = 900001;
    guest.name = "Overlay guest";
    guest.kind = hh::game::PersonKind::Guest;
    guest.state = hh::game::PersonState::Waiting;
    guest.position = {0, 1, 8};
    guest.satisfaction = 20.0;
    guest.queueWaitSeconds = 300;
    diagnosticSnapshot.people.push_back(guest);

    hh::game::PersonView employee;
    employee.id = 900002;
    employee.name = "Overlay employee";
    employee.kind = hh::game::PersonKind::Housekeeper;
    employee.state = hh::game::PersonState::Working;
    employee.position = {0, 3, 8};
    employee.onShift = true;
    diagnosticSnapshot.people.push_back(employee);

    hh::game::TaskView task;
    task.id = 900003;
    task.kind = hh::game::TaskKind::Turnover;
    task.status = hh::game::TaskStatus::Blocked;
    task.targetId = diagnosticSnapshot.rooms.front().id;
    task.target = diagnosticSnapshot.rooms.front().door;
    diagnosticSnapshot.tasks.push_back(task);

    options.overlay = Overlay::Natural;
    const auto diagnosticBaseline = worldScene(diagnosticSnapshot, options, &assets);
    for (const auto mode : std::array{
             Overlay::GuestSatisfaction, Overlay::StaffUtilization,
             Overlay::QueueWait, Overlay::OpenTaskDensity}) {
      options.overlay = mode;
      const auto diagnostic = worldScene(diagnosticSnapshot, options, &assets);
      require(diagnostic.items.size() == diagnosticBaseline.items.size(),
              "management overlay changed procedural geometry");
      require(diagnostic.meshes.size() == diagnosticBaseline.meshes.size(),
              "management overlay changed asset-backed geometry");
      require(hasDifferentDiagnosticColor(diagnosticBaseline, diagnostic),
              "available management overlay has no world diagnostic colors");
    }

    // With the full asset set people are models, and an overlay marks the
    // people it is about with its colour.
    options.overlay = Overlay::Natural;
    const auto modelled = worldScene(diagnosticSnapshot, options, &resolved);
    options.overlay = Overlay::GuestSatisfaction;
    const auto marked = worldScene(diagnosticSnapshot, options, &resolved);
    require(containsHandle(modelled, 487) || containsHandle(modelled, 488),
            "housekeeper did not use a character model");
    require(modelled.meshes.size() == marked.meshes.size(),
            "overlay changed the character models");
    // One unhappy guest: the marker over their head becomes mat plus marker.
    require(marked.items.size() == modelled.items.size() + 1,
            "satisfaction overlay did not mark exactly the guest");

    auto family = diagnosticSnapshot;
    family.people.clear();
    guest.profile.archetype = hh::game::GuestArchetype::FamilyLeisure;
    guest.partyIndex = 2;
    family.people.push_back(guest);
    options.overlay = Overlay::Natural;
    const auto familyScene = worldScene(family, options, &resolved);
    require(containsHandle(familyScene, 461) || containsHandle(familyScene, 462),
            "family party has no child");

    hh::game::SimulationView motionSnapshot;
    motionSnapshot.width = 10;
    motionSnapshot.height = 10;
    motionSnapshot.floors = 1;
    motionSnapshot.elapsedSeconds = 1;
    hh::game::PersonView traveler;
    traveler.id = 7;
    traveler.name = "Motion traveler";
    traveler.kind = hh::game::PersonKind::Guest;
    traveler.state = hh::game::PersonState::Traveling;
    traveler.position = {0, 3, 3};
    motionSnapshot.people.push_back(traveler);

    WorldViewOptions motionOptions;
    const auto animatedMotion = worldScene(motionSnapshot, motionOptions, nullptr);
    motionOptions.reducedMotion = true;
    const auto reducedMotion = worldScene(motionSnapshot, motionOptions, nullptr);
    require(!sameBoxGeometry(animatedMotion, reducedMotion),
            "reduced motion did not suppress procedural walking gait");

    auto laterMotionSnapshot = motionSnapshot;
    laterMotionSnapshot.elapsedSeconds = 47;
    const auto reducedMotionLater =
        worldScene(laterMotionSnapshot, motionOptions, nullptr);
    require(sameBoxGeometry(reducedMotion, reducedMotionLater),
            "reduced-motion world geometry still depends on presentation time");

    options.showPreview = true;
    options.previewSize = 6;
    options.previewValid = false;
    options.hoverX = snapshot.width - 1;
    options.hoverY = snapshot.height - 1;
    const auto ghost = worldScene(snapshot, options, &assets).items.back();
    require(ghost.size.x == 1 && ghost.size.z == 1,
            "out-of-map preview was not clipped");
    require(ghost.color.r > ghost.color.g, "invalid preview must be red");
    require(game.save() == before,
            "world rendering mutated authoritative state");
    std::cout << "World asset bindings, geometry, overlays and read-only rendering passed\n";
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
