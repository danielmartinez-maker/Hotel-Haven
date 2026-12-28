#include "hh/game/RoomTopology.h"
#include <iostream>
#include <stdexcept>
#include <string>

using namespace hh::game;

namespace {
void require(bool value, const std::string &message) {
  if (!value)
    throw std::runtime_error(message);
}

BuildingLayout openFloor(int width, int height) {
  BuildingLayout layout{width, height, 1, {}, EdgeMap(width, height, 1), {}};
  layout.map.assign(static_cast<std::size_t>(width * height), TileKind::Floor);
  layout.obstacles.assign(layout.map.size(), 0);
  return layout;
}

void outline(BuildingLayout &layout, int left, int top, int right, int bottom,
             EdgeKind kind = EdgeKind::Wall) {
  for (int x = left; x <= right; ++x) {
    layout.edges.set(edgeForSide({0, x, top}, GridSide::North), kind);
    layout.edges.set(edgeForSide({0, x, bottom}, GridSide::South), kind);
  }
  for (int y = top; y <= bottom; ++y) {
    layout.edges.set(edgeForSide({0, left, y}, GridSide::West), kind);
    layout.edges.set(edgeForSide({0, right, y}, GridSide::East), kind);
  }
}

void edges_have_one_name_and_stay_on_the_property() {
  require(edgeForSide({0, 2, 2}, GridSide::East) ==
              edgeForSide({0, 3, 2}, GridSide::West),
          "shared vertical border has two names");
  require(edgeForSide({0, 2, 2}, GridSide::South) ==
              edgeForSide({0, 2, 3}, GridSide::North),
          "shared horizontal border has two names");
  EdgeMap edges(4, 3, 2);
  require(edges.valid(edgeForSide({1, 3, 2}, GridSide::East)) &&
              edges.valid(edgeForSide({1, 3, 2}, GridSide::South)),
          "outer border rejected");
  require(!edges.valid({0, 4, 0, EdgeAxis::Horizontal}) &&
              !edges.valid({0, 0, 3, EdgeAxis::Vertical}) &&
              !edges.valid({2, 0, 0, EdgeAxis::Vertical}) &&
              !edges.valid({0, -1, 0, EdgeAxis::Vertical}),
          "border outside the property accepted");
  const auto door = edgeForSide({1, 3, 2}, GridSide::East);
  edges.set(door, EdgeKind::Door);
  edges.set({0, 1, 1, EdgeAxis::Horizontal}, EdgeKind::Wall);
  const auto all = edges.all();
  require(all.size() == 2 && all[0].kind == EdgeKind::Wall &&
              all[1].edge == door && all[1].kind == EdgeKind::Door,
          "edges did not list in order");
}

void thin_walls_make_a_room() {
  auto layout = openFloor(8, 8);
  require(detectRegions(layout, 0, {}).empty(), "open floor became a room");
  outline(layout, 2, 2, 4, 5);
  auto regions = detectRegions(layout, 0, {});
  require(regions.size() == 1 && regions[0].tiles.size() == 12 &&
              regions[0].doorTiles.empty(),
          "walls did not enclose one room");
  layout.edges.set(edgeForSide({0, 3, 5}, GridSide::South), EdgeKind::Door);
  regions = detectRegions(layout, 0, {});
  require(regions.size() == 1 &&
              regions[0].doorTiles == std::vector<Position>{{0, 3, 5}},
          "door tile missing");
  layout.edges.set(edgeForSide({0, 2, 2}, GridSide::West), EdgeKind::Open);
  require(detectRegions(layout, 0, {}).empty(), "a gap still made a room");
}

void solid_tiles_and_thin_walls_mix() {
  auto layout = openFloor(8, 8);
  // Solid tiles north and west, thin walls south and east.
  for (int i = 1; i <= 4; ++i) {
    layout.map[layout.index({0, i, 1})] = TileKind::Wall;
    layout.map[layout.index({0, 1, i})] = TileKind::Wall;
  }
  for (int i = 2; i <= 4; ++i) {
    layout.edges.set(edgeForSide({0, i, 4}, GridSide::South), EdgeKind::Wall);
    layout.edges.set(edgeForSide({0, 4, i}, GridSide::East), EdgeKind::Wall);
  }
  layout.map[layout.index({0, 3, 1})] = TileKind::Door;
  layout.map[layout.index({0, 2, 2})] = TileKind::Bathroom;
  const auto regions = detectRegions(layout, 0, {});
  require(regions.size() == 1 && regions[0].tiles.size() == 9 &&
              regions[0].doorTiles == std::vector<Position>{{0, 3, 2}},
          "mixed walls did not enclose one room");
}

void lobbies_and_prefab_corridors_are_not_rooms() {
  auto layout = openFloor(8, 8);
  outline(layout, 2, 2, 4, 5);
  layout.map[layout.index({0, 3, 3})] = TileKind::Lobby;
  require(detectRegions(layout, 0, {}).empty(), "a lobby became a guest room");
  layout.map[layout.index({0, 3, 3})] = TileKind::Floor;
  // A prefab whose door opens into the enclosed area makes it a corridor.
  layout.map[layout.index({0, 3, 2})] = TileKind::Door;
  require(detectRegions(layout, 0, {{3, 2, 1, 1}}).empty(),
          "a corridor became a guest room");
  require(detectRegions(layout, 0, {}).size() == 1,
          "a player-built door tile was mistaken for a prefab");
}

void split_and_merge_keep_identity() {
  auto layout = openFloor(9, 5);
  outline(layout, 1, 1, 6, 3);
  const auto whole = detectRegions(layout, 0, {});
  require(matchRegions({}, whole) == std::vector<EntityId>{0}, "new room");
  require(matchRegions({{42, whole[0].tiles}}, whole) ==
              std::vector<EntityId>{42},
          "unchanged room lost its identity");
  for (int y = 1; y <= 3; ++y)
    layout.edges.set(edgeForSide({0, 2, y}, GridSide::East), EdgeKind::Wall);
  const auto uneven = detectRegions(layout, 0, {});
  require(matchRegions({{42, whole[0].tiles}}, uneven) ==
              (std::vector<EntityId>{0, 42}),
          "largest part did not keep the room");
  require(matchRegions({{50, uneven[0].tiles}, {42, uneven[1].tiles}},
                       whole) == std::vector<EntityId>{42},
          "merge did not keep the lowest ID");
  for (int y = 1; y <= 3; ++y) {
    layout.edges.set(edgeForSide({0, 2, y}, GridSide::East), EdgeKind::Open);
    layout.edges.set(edgeForSide({0, 3, y}, GridSide::East), EdgeKind::Wall);
  }
  require(matchRegions({{42, whole[0].tiles}}, detectRegions(layout, 0, {})) ==
              (std::vector<EntityId>{42, 0}),
          "an even split did not favor the first part");
}

void walls_and_furniture_stop_walking() {
  auto layout = openFloor(5, 1);
  layout.edges.set(edgeForSide({0, 1, 0}, GridSide::East), EdgeKind::Wall);
  auto reached = layout.reachableFrom({0, 0, 0});
  require(reached[1] && !reached[2], "a wall did not stop walking");
  layout.edges.set(edgeForSide({0, 1, 0}, GridSide::East), EdgeKind::Door);
  layout.obstacles[3] = 1;
  reached = layout.reachableFrom({0, 0, 0});
  require(reached[2] && !reached[3] && !reached[4],
          "a door blocked, or furniture did not");
}
} // namespace

int main() {
  try {
    edges_have_one_name_and_stay_on_the_property();
    thin_walls_make_a_room();
    solid_tiles_and_thin_walls_mix();
    lobbies_and_prefab_corridors_are_not_rooms();
    split_and_merge_keep_identity();
    walls_and_furniture_stop_walking();
  } catch (const std::exception &error) {
    std::cerr << "FAIL: " << error.what() << '\n';
    return 1;
  }
  std::cout << "All room topology tests passed\n";
  return 0;
}
