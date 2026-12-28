#include "hh/game/RoomTopology.h"

#include <algorithm>
#include <array>
#include <map>
#include <queue>
#include <stdexcept>
#include <tuple>

namespace hh::game {
namespace {
constexpr std::array<GridSide, 4> allSides{GridSide::North, GridSide::East,
                                           GridSide::South, GridSide::West};

bool tileOrder(Position a, Position b) noexcept {
  return std::tie(a.floor, a.y, a.x) < std::tie(b.floor, b.y, b.x);
}
bool roomKind(TileKind kind) noexcept {
  return kind == TileKind::Floor || kind == TileKind::Bathroom;
}
} // namespace

bool detail::passableKind(TileKind kind) noexcept {
  return kind != TileKind::Empty && kind != TileKind::Wall;
}

GridEdge edgeForSide(Position tile, GridSide side) noexcept {
  switch (side) {
  case GridSide::North:
    return {tile.floor, tile.x, tile.y, EdgeAxis::Horizontal};
  case GridSide::South:
    return {tile.floor, tile.x, tile.y + 1, EdgeAxis::Horizontal};
  case GridSide::West:
    return {tile.floor, tile.x, tile.y, EdgeAxis::Vertical};
  case GridSide::East:
    break;
  }
  return {tile.floor, tile.x + 1, tile.y, EdgeAxis::Vertical};
}

Position neighborOnSide(Position tile, GridSide side) noexcept {
  switch (side) {
  case GridSide::North:
    return {tile.floor, tile.x, tile.y - 1};
  case GridSide::South:
    return {tile.floor, tile.x, tile.y + 1};
  case GridSide::West:
    return {tile.floor, tile.x - 1, tile.y};
  case GridSide::East:
    break;
  }
  return {tile.floor, tile.x + 1, tile.y};
}

EdgeTiles tilesBesideEdge(GridEdge edge) noexcept {
  const Position after{edge.floor, edge.x, edge.y};
  return {neighborOnSide(after, edge.axis == EdgeAxis::Horizontal
                                    ? GridSide::North
                                    : GridSide::West),
          after};
}

EdgeMap::EdgeMap(int width, int height, int floors)
    : width_(width), height_(height), floors_(floors),
      kinds_(static_cast<std::size_t>(width + 1) * (height + 1) * floors * 2,
             EdgeKind::Open) {}

bool EdgeMap::valid(GridEdge edge) const noexcept {
  if (edge.axis != EdgeAxis::Horizontal && edge.axis != EdgeAxis::Vertical)
    return false;
  const bool horizontal = edge.axis == EdgeAxis::Horizontal;
  return edge.floor >= 0 && edge.floor < floors_ && edge.x >= 0 &&
         edge.y >= 0 && edge.x < width_ + (horizontal ? 0 : 1) &&
         edge.y < height_ + (horizontal ? 1 : 0);
}

std::size_t EdgeMap::index(GridEdge edge) const noexcept {
  return ((static_cast<std::size_t>(edge.floor) * (height_ + 1) + edge.y) *
              (width_ + 1) +
          edge.x) *
             2 +
         (edge.axis == EdgeAxis::Vertical ? 1 : 0);
}

EdgeKind EdgeMap::at(GridEdge edge) const noexcept {
  return valid(edge) ? kinds_[index(edge)] : EdgeKind::Open;
}

void EdgeMap::set(GridEdge edge, EdgeKind kind) {
  if (!valid(edge))
    throw std::invalid_argument("edge lies outside the property");
  kinds_[index(edge)] = kind;
}

std::vector<ConstructionEdgeView> EdgeMap::all() const {
  std::vector<ConstructionEdgeView> result;
  for (std::size_t i = 0; i < kinds_.size(); ++i) {
    if (kinds_[i] == EdgeKind::Open)
      continue;
    const auto cell = static_cast<int>(i / 2);
    const int row = cell / (width_ + 1);
    result.push_back({{row / (height_ + 1), cell % (width_ + 1),
                       row % (height_ + 1),
                       i % 2 ? EdgeAxis::Vertical : EdgeAxis::Horizontal},
                      kinds_[i]});
  }
  return result;
}

bool BuildingLayout::passable(Position p) const noexcept {
  if (!inside(p))
    return false;
  const auto at = static_cast<std::size_t>(index(p));
  return detail::passableKind(map[at]) && obstacles[at] == 0;
}

std::vector<bool> BuildingLayout::reachableFrom(Position start) const {
  std::vector<bool> reached(map.size(), false);
  if (!passable(start))
    return reached;
  std::queue<Position> pending;
  pending.push(start);
  reached[static_cast<std::size_t>(index(start))] = true;
  while (!pending.empty()) {
    const auto current = pending.front();
    pending.pop();
    forEachNeighbor(current, [&](Position next) {
      const auto at = static_cast<std::size_t>(index(next));
      if (!reached[at]) {
        reached[at] = true;
        pending.push(next);
      }
    });
  }
  return reached;
}

std::vector<RoomRegion>
detectRegions(const BuildingLayout &layout, int floor,
              const std::vector<PrefabFootprint> &prefabs) {
  const auto cells =
      static_cast<std::size_t>(layout.width) * layout.height;
  const auto cell = [&](Position p) {
    return static_cast<std::size_t>(p.y) * layout.width + p.x;
  };
  std::vector<bool> prefab(cells, false);
  for (const auto &room : prefabs)
    for (int y = room.y; y < room.y + room.height; ++y)
      for (int x = room.x; x < room.x + room.width; ++x)
        prefab[cell({floor, x, y})] = true;

  std::vector<RoomRegion> regions;
  std::vector<bool> visited(cells, false);
  for (int y = 0; y < layout.height; ++y)
    for (int x = 0; x < layout.width; ++x) {
      const Position first{floor, x, y};
      const auto kindAt = [&](Position p) {
        return layout.map[static_cast<std::size_t>(layout.index(p))];
      };
      if (visited[cell(first)] || prefab[cell(first)] ||
          !roomKind(kindAt(first)))
        continue;
      RoomRegion region;
      bool isRoom = true;
      std::queue<Position> pending;
      pending.push(first);
      visited[cell(first)] = true;
      while (!pending.empty()) {
        const auto tile = pending.front();
        pending.pop();
        region.tiles.push_back(tile);
        for (const auto side : allSides) {
          const auto edge = layout.edges.at(edgeForSide(tile, side));
          if (edge == EdgeKind::Wall)
            continue;
          if (edge == EdgeKind::Door) {
            region.doorTiles.push_back(tile);
            continue;
          }
          const auto next = neighborOnSide(tile, side);
          if (!layout.inside(next)) {
            isRoom = false;
            continue;
          }
          const auto kind = kindAt(next);
          if (kind == TileKind::Wall)
            continue;
          if (kind == TileKind::Door) {
            if (prefab[cell(next)])
              isRoom = false;
            else
              region.doorTiles.push_back(tile);
            continue;
          }
          if (!roomKind(kind)) {
            isRoom = false;
            continue;
          }
          if (!visited[cell(next)]) {
            visited[cell(next)] = true;
            pending.push(next);
          }
        }
      }
      if (!isRoom)
        continue;
      std::sort(region.tiles.begin(), region.tiles.end(), tileOrder);
      std::sort(region.doorTiles.begin(), region.doorTiles.end(), tileOrder);
      region.doorTiles.erase(
          std::unique(region.doorTiles.begin(), region.doorTiles.end()),
          region.doorTiles.end());
      regions.push_back(std::move(region));
    }
  return regions;
}

std::vector<EntityId> matchRegions(const std::vector<KnownRegion> &known,
                                   const std::vector<RoomRegion> &regions) {
  std::map<std::tuple<int, int, int>, std::size_t> regionAt;
  for (std::size_t i = 0; i < regions.size(); ++i)
    for (const auto tile : regions[i].tiles)
      regionAt.emplace(std::tuple{tile.floor, tile.y, tile.x}, i);

  std::vector<EntityId> ids(regions.size(), 0);
  for (const auto &room : known) {
    std::map<std::size_t, std::size_t> overlap;
    for (const auto tile : room.tiles)
      if (const auto found = regionAt.find({tile.floor, tile.y, tile.x});
          found != regionAt.end())
        ++overlap[found->second];
    if (overlap.empty())
      continue;
    // Regions are ordered by first tile, so the first maximum breaks ties.
    const auto heir = std::max_element(
        overlap.begin(), overlap.end(),
        [](const auto &a, const auto &b) { return a.second < b.second; });
    auto &id = ids[heir->first];
    id = id == 0 ? room.id : std::min(id, room.id);
  }
  return ids;
}

} // namespace hh::game
