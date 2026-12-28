#include "LiveBuildCatalog.h"
#include "WorldView.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <set>
#include <stdexcept>

using namespace hh::client;
using namespace hh::game;

namespace {
void require(bool value, const char *message) {
  if (!value)
    throw std::runtime_error(message);
}
ConstructionSnapshot built(const SimulationEconomyBridge &hotel) {
  return hotel.physicalSimulation().constructionSnapshot();
}
void build(SimulationEconomyBridge &hotel, Tool tool, Position at, int turns) {
  const BuildTarget target{tool, at, turns, hotel.view().rooms.size()};
  const auto check = previewBuildTool(hotel, target, built(hotel));
  const auto cash = hotel.view().economy.cashCents;
  const auto result = applyBuildTool(hotel, target, built(hotel));
  if (!check.ok || !result.ok)
    throw std::runtime_error(toolName(tool) + ": " + result.message);
  require(cash - hotel.view().economy.cashCents == check.costCents,
          "the preview showed another price than was paid");
}
bool boxAt(const hh::renderer::RenderScene &scene, float x, float z,
           hh::renderer::RenderCategory category) {
  return std::any_of(scene.items.begin(), scene.items.end(),
                     [&](const auto &item) {
                       return item.category == category &&
                              std::abs(item.center.x - x) < .01f &&
                              std::abs(item.center.z - z) < .01f;
                     });
}

void catalogue_matches_tools_and_prices() {
  std::set<std::string> names;
  for (const auto &entry : liveBuildCatalogEntries()) {
    require(entry.item.id == toolName(entry.tool), "catalogue id mismatch");
    require(liveBuildTool(entry.item.id) == entry.tool, "tool lookup");
    require(names.insert(entry.item.id).second, "two tools share a name");
  }
  for (int tool = 1; tool <= static_cast<int>(Tool::RemoveFurniture); ++tool)
    require(names.contains(toolName(static_cast<Tool>(tool))),
            "a build tool is missing from the catalogue");
}

void rotation_picks_the_side() {
  const auto edge = [](int turns) {
    return constructionFor({Tool::ThinWall, {0, 5, 5}, turns, 0}, {})
        ->edges.front()
        .edge;
  };
  require(edge(0) == edgeForSide({0, 5, 5}, GridSide::North) &&
              edge(1) == edgeForSide({0, 5, 5}, GridSide::East) &&
              edge(2) == edgeForSide({0, 5, 5}, GridSide::South) &&
              edge(3) == edgeForSide({0, 5, 5}, GridSide::West) &&
              edge(4) == edge(0),
          "turning a wall did not move it clockwise");
  require(!constructionFor({Tool::Floor, {0, 5, 5}, 0, 0}, {}),
          "a floor tile became furniture");
  require(!toolRotates(Tool::Bedroom) && toolRotates(Tool::DoubleBed),
          "wrong tools rotate");
}

// Everything a player does with the mouse to make a room, and what they see.
void a_room_is_built_with_the_tools_and_drawn() {
  auto hotel = SimulationEconomyBridge::tutorial(5);
  const auto roomsBefore = hotel.view().rooms.size();
  for (int x = 14; x <= 17; ++x)
    for (int y = 4; y <= 7; ++y)
      build(hotel, Tool::Floor, {0, x, y}, 0);
  for (int i = 0; i < 4; ++i) {
    build(hotel, Tool::ThinWall, {0, 14 + i, 4}, 0);
    build(hotel, Tool::ThinWall, {0, 17, 4 + i}, 1);
    build(hotel, i == 2 ? Tool::ThinDoor : Tool::ThinWall, {0, 14 + i, 7}, 2);
    build(hotel, Tool::ThinWall, {0, 14, 4 + i}, 3);
  }
  build(hotel, Tool::DoubleBed, {0, 14, 4}, 0);
  build(hotel, Tool::Toilet, {0, 17, 4}, 0);
  build(hotel, Tool::Sink, {0, 17, 5}, 1);
  build(hotel, Tool::Shower, {0, 17, 6}, 0);
  build(hotel, Tool::Lamp, {0, 14, 7}, 0);
  const auto view = hotel.view();
  require(view.rooms.size() == roomsBefore + 1 &&
              view.rooms.back().status == RoomStatus::VacantReady,
          "the tools did not make a room that can be sold");
  const auto &room = view.rooms.back();
  require(roomAtTile(view, {0, 15, 5}) == &room &&
              roomAtTile(view, {0, 13, 5}) != &room &&
              roomAtTile(view, {1, 15, 5}) == nullptr,
          "clicking picks the wrong room");

  const auto construction = built(hotel);
  WorldViewOptions options;
  options.selected = room.id;
  const auto bare = worldScene(view, options);
  options.construction = &construction;
  const auto scene = worldScene(view, options);
  using hh::renderer::RenderCategory;
  require(boxAt(scene, 14.5f, 4.f, RenderCategory::Wall) &&
              boxAt(scene, 18.f, 5.5f, RenderCategory::Wall),
          "thin walls are not drawn on their edges");
  require(!boxAt(scene, 16.5f, 8.f, RenderCategory::Wall) ||
              boxAt(scene, 16.03f, 8.f, RenderCategory::Wall),
          "the door is drawn as a wall");
  require(scene.items.size() > bare.items.size() + 30, "furniture not drawn");
  // Without the real furniture there must be none: a player's room never
  // shows the built-in set of a ready-made one.
  for (const auto &item : bare.items)
    require(item.category != RenderCategory::Object ||
                !(item.center.x > 14.8f && item.center.x < 15.2f &&
                  item.center.z > 4.f && item.center.z < 6.f),
            "a player-built room shows furniture nobody placed");
  require(scene.focusTarget.has_value(), "selected room has no focus");

  const auto ghost =
      constructionFor({Tool::ThinWall, {0, 15, 5}, 1, 0}, construction);
  options.showPreview = true;
  options.hoverX = 15;
  options.hoverY = 5;
  options.ghost = &*ghost;
  require(boxAt(worldScene(view, options), 16.f, 5.5f,
                RenderCategory::Selection),
          "the wall preview is not on the side it will be built");

  build(hotel, Tool::RemoveFurniture, {0, 15, 5}, 0);
  require(hotel.view().rooms.back().status == RoomStatus::Incomplete,
          "removing the bed by its corner did nothing");
  const auto empty = applyBuildTool(
      hotel, {Tool::RemoveFurniture, {0, 15, 5}, 0, 0}, built(hotel));
  require(!empty.ok && empty.message == "There is no furniture here to remove",
          "removing nothing was accepted");
  build(hotel, Tool::RemoveThinWall, {0, 14, 4}, 0);
  require(hotel.view().rooms.size() == roomsBefore, "opened room remains");
}
} // namespace

int main() {
  try {
    catalogue_matches_tools_and_prices();
    rotation_picks_the_side();
    a_room_is_built_with_the_tools_and_drawn();
    std::cout << "build tools passed\n";
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
