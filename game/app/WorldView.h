#pragma once
#include "hh/game/BuildingSystems.h"
#include "hh/game/BuildJobs.h"
#include "hh/game/Construction.h"
#include "hh/game/Simulation.h"
#include "hh/renderer/RenderScene.h"
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

namespace hh::client {
enum class Overlay {
  Natural,
  Status,
  Cleanliness,
  Condition,
  GuestSatisfaction,
  StaffUtilization,
  QueueWait,
  OpenTaskDensity
};

struct WorldAssetVisual {
  hh::renderer::AssetHandle handle;
  hh::renderer::Aabb localBounds;
  bool translucent{};
};

// Resolved once at client startup. WorldView consumes only compact renderer
// handles and local bounds; it never performs filesystem or string-ID lookup.
struct WorldAssetSet {
  std::optional<WorldAssetVisual> straightStair;
  std::optional<WorldAssetVisual> guestBed;
  std::optional<WorldAssetVisual> nightstand;
  std::optional<WorldAssetVisual> guestDesk;
  std::optional<WorldAssetVisual> bathroomVanity;
  std::optional<WorldAssetVisual> bathroomToilet;
  std::optional<WorldAssetVisual> showerGlass;
  std::optional<WorldAssetVisual> receptionDesk;
  std::optional<WorldAssetVisual> pottedPlant;
  std::optional<WorldAssetVisual> treeSmall;
  std::optional<WorldAssetVisual> treeLarge;
  std::optional<WorldAssetVisual> hedge;
  std::optional<WorldAssetVisual> streetLamp;
  std::optional<WorldAssetVisual> singleBed;
  std::optional<WorldAssetVisual> chair;
  std::optional<WorldAssetVisual> bedsideLamp;
  std::optional<WorldAssetVisual> floorLamp;
  std::optional<WorldAssetVisual> bathtub;
  std::optional<WorldAssetVisual> wallSconce;
  std::optional<WorldAssetVisual> securityCamera;
  std::optional<WorldAssetVisual> passengerElevator;
  std::optional<WorldAssetVisual> serviceElevator;
  std::optional<WorldAssetVisual> generator;
  std::optional<WorldAssetVisual> waterTank;
  std::optional<WorldAssetVisual> linenShelf;
  std::optional<WorldAssetVisual> suitcase;
  // Other colours of the guest bed, so rooms do not all look the same.
  std::vector<WorldAssetVisual> bedVariants;
  // Guests are HH_A451-480 then HH_A781-790; jobs have two looks each.
  std::vector<WorldAssetVisual> guests;
  std::vector<WorldAssetVisual> receptionists;
  std::vector<WorldAssetVisual> housekeepers;
  std::vector<WorldAssetVisual> maintenance;
};

using WorldAssetResolver =
    std::function<WorldAssetVisual(std::string_view assetId)>;

// The string IDs are an installation/startup concern only. This converts them
// once to the compact visual records consumed by every subsequent frame.
WorldAssetSet resolveWorldAssets(const WorldAssetResolver &resolver);

struct WorldViewOptions {
  int floor{};
  hh::game::EntityId selected{};
  Overlay overlay{Overlay::Natural};
  int hoverX{-1}, hoverY{-1};
  float previewSize{1};
  bool showPreview{}, previewValid{};
  bool reducedMotion{};
  // Thin walls, doors and furniture; what the build tool would add.
  const hh::game::ConstructionSnapshot *construction{};
  const hh::game::ConstructionCommand *ghost{};
};

// The room a tile belongs to, if any.
const hh::game::RoomView *roomAtTile(const hh::game::SimulationView &view,
                                     hh::game::Position tile) noexcept;

void buildWorldScene(
    hh::renderer::RenderScene &out,
    const hh::game::SimulationView &,
    const WorldViewOptions &,
    const WorldAssetSet *assets = nullptr);

hh::renderer::RenderScene worldScene(
    const hh::game::SimulationView &,
    const WorldViewOptions &,
    const WorldAssetSet *assets = nullptr);
} // namespace hh::client
