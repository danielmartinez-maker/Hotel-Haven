#pragma once

#include "hh/game/Simulation.h"

#include <cstdint>
#include <vector>

namespace hh::game {

enum class GridSide { North, East, South, West };

// Horizontal edges are the north border of tile (x, y); vertical edges are its
// west border. Every border between two tiles therefore has exactly one name.
enum class EdgeAxis { Horizontal, Vertical };

struct GridEdge {
  int floor{};
  int x{};
  int y{};
  EdgeAxis axis{EdgeAxis::Horizontal};
  bool operator==(const GridEdge &) const = default;
};

enum class EdgeKind : std::uint8_t { Open, Wall, Door };

struct ConstructionEdgeView {
  GridEdge edge;
  EdgeKind kind{EdgeKind::Wall};
  bool operator==(const ConstructionEdgeView &) const = default;
};

[[nodiscard]] GridEdge edgeForSide(Position tile, GridSide side) noexcept;
[[nodiscard]] Position neighborOnSide(Position tile, GridSide side) noexcept;

// The two tiles an edge separates; either may lie outside the property.
struct EdgeTiles {
  Position before; // north or west of the edge
  Position after;  // south or east of the edge
};
[[nodiscard]] EdgeTiles tilesBesideEdge(GridEdge edge) noexcept;

// Thin walls and doors for a whole building, with constant-time lookup.
class EdgeMap {
public:
  EdgeMap() = default;
  EdgeMap(int width, int height, int floors);

  // True for borders of any tile on the property, including its outline.
  [[nodiscard]] bool valid(GridEdge edge) const noexcept;
  [[nodiscard]] EdgeKind at(GridEdge edge) const noexcept;
  void set(GridEdge edge, EdgeKind kind);
  // Every wall and door in floor, y, x, axis order.
  [[nodiscard]] std::vector<ConstructionEdgeView> all() const;

private:
  [[nodiscard]] std::size_t index(GridEdge edge) const noexcept;
  int width_{};
  int height_{};
  int floors_{};
  std::vector<EdgeKind> kinds_;
};

// Tiles, edges and obstacles: everything that decides where rooms are and
// where people can walk. Cheap to copy, so changes are tried on a copy first.
struct BuildingLayout {
  int width{};
  int height{};
  int floors{};
  std::vector<TileKind> map;
  EdgeMap edges;
  // Non-zero where furniture stands in the way.
  std::vector<std::uint8_t> obstacles;

  [[nodiscard]] int index(Position p) const noexcept {
    return (p.floor * height + p.y) * width + p.x;
  }
  [[nodiscard]] bool inside(Position p) const noexcept {
    return p.floor >= 0 && p.floor < floors && p.x >= 0 && p.x < width &&
           p.y >= 0 && p.y < height;
  }
  [[nodiscard]] bool passable(Position p) const noexcept;

  template <typename Visitor>
  void forEachNeighbor(Position p, Visitor &&visit) const {
    constexpr GridSide sides[] = {GridSide::East, GridSide::West,
                                  GridSide::South, GridSide::North};
    for (const auto side : sides) {
      const auto next = neighborOnSide(p, side);
      if (passable(next) && edges.at(edgeForSide(p, side)) != EdgeKind::Wall)
        visit(next);
    }
    if (!inside(p) || map[static_cast<std::size_t>(index(p))] != TileKind::Stairs)
      return;
    for (const int floor : {p.floor + 1, p.floor - 1}) {
      const Position next{floor, p.x, p.y};
      if (passable(next) &&
          map[static_cast<std::size_t>(index(next))] == TileKind::Stairs)
        visit(next);
    }
  }
  [[nodiscard]] std::vector<bool> reachableFrom(Position start) const;
};

// A prefab room owns its rectangle; detection treats it as solid.
struct PrefabFootprint {
  int x{};
  int y{};
  int width{};
  int height{};
};

struct RoomRegion {
  // In y, x order.
  std::vector<Position> tiles;
  // Tiles just inside each door, in the same order, without repeats.
  std::vector<Position> doorTiles;
};

// Finds every area of floor and bathroom tiles on one floor that walls and
// doors close off completely. Areas a prefab room opens onto are corridors and
// are left out. Regions come back ordered by their first tile.
[[nodiscard]] std::vector<RoomRegion>
detectRegions(const BuildingLayout &layout, int floor,
              const std::vector<PrefabFootprint> &prefabs);

struct KnownRegion {
  EntityId id{};
  std::vector<Position> tiles;
};

// Decides which existing room each region is. On a split the largest part
// keeps the ID (the earliest part on a tie); on a merge the lowest ID wins.
// Zero marks a new room.
[[nodiscard]] std::vector<EntityId>
matchRegions(const std::vector<KnownRegion> &known,
             const std::vector<RoomRegion> &regions);

namespace detail {
[[nodiscard]] bool passableKind(TileKind kind) noexcept;
}

} // namespace hh::game
