#include "hh/game/Construction.h"
#include <algorithm>
#include <array>

namespace hh::game::detail {
namespace {
using enum ConstructionSupport;
constexpr std::array definitions{
    ConstructionDefinition{"chair", 1, 1, Floor, false, false, 7500,
                           {1, 0, 0, 0, 1}, "Chair"},
    ConstructionDefinition{"desk", 2, 1, Floor, true, true, 15000,
                           {2, 0, 0, 0, 1}, "Desk"},
    ConstructionDefinition{"single_bed", 1, 2, Floor, true, true, 30000,
                           {2, 0, 0, 0, 1}, "Single bed", 1},
    ConstructionDefinition{"guest_bed", 2, 1, Floor, true, true, 25000,
                           {2, 1, 0, 0, 2}, "Compact bed", 1},
    ConstructionDefinition{"double_bed", 2, 2, Floor, true, true, 60000,
                           {3, 0, 0, 0, 2}, "Double bed", 2},
    ConstructionDefinition{"nightstand", 1, 1, Floor, true, false, 7500,
                           {1, 0, 0, 0, 1}, "Nightstand"},
    ConstructionDefinition{"toilet", 1, 1, Floor, true, true, 15000,
                           {0, 0, 0, 2, 1}, "Toilet", 0, true},
    ConstructionDefinition{"sink", 1, 1, Floor, true, true, 15000,
                           {0, 0, 0, 2, 1}, "Sink", 0, false, true},
    ConstructionDefinition{"shower", 1, 1, Floor, true, true, 15000,
                           {0, 1, 0, 2, 1}, "Shower", 0, false, false, true},
    ConstructionDefinition{"bath", 2, 1, Floor, true, true, 30000,
                           {0, 1, 0, 3, 1}, "Bath", 0, false, false, true},
    ConstructionDefinition{"light", 1, 1, Floor, false, false, 7500,
                           {0, 0, 1, 0, 1}, "Floor lamp", 0, false, false,
                           false, true},
    ConstructionDefinition{"plant", 1, 1, Floor, false, false, 3000,
                           {0, 0, 0, 0, 1}, "Plant"},
    ConstructionDefinition{"wall_sconce", 1, 1, Wall, false, false, 8000,
                           {0, 0, 1, 0, 1}, "Wall sconce", 0, false, false,
                           false, true},
    ConstructionDefinition{"power_source", 1, 1, Floor, true, true, 30000,
                           {0, 0, 3, 0, 2}, "Power source"},
    ConstructionDefinition{"water_source", 1, 1, Floor, true, true, 30000,
                           {0, 0, 0, 3, 2}, "Water source"},
    ConstructionDefinition{"fire_alarm", 1, 1, Wall, false, false, 12000,
                           {0, 0, 1, 0, 1}, "Fire alarm"},
    ConstructionDefinition{"security_camera", 1, 1, Wall, false, false, 16000,
                           {0, 0, 1, 0, 2}, "Security camera"},
    ConstructionDefinition{"passenger_elevator", 1, 1, Floor, true, true,
                           100000, {1, 1, 3, 1, 4}, "Passenger elevator"},
    ConstructionDefinition{"service_elevator", 1, 1, Floor, true, true, 120000,
                           {2, 1, 3, 1, 5}, "Service elevator"},
};
} // namespace

std::span<const ConstructionDefinition> constructionCatalogue() noexcept {
  return definitions;
}

const ConstructionDefinition *
constructionDefinition(std::string_view typeId) noexcept {
  const auto it = std::find_if(definitions.begin(), definitions.end(),
                               [&](const ConstructionDefinition &definition) {
                                 return definition.typeId == typeId;
                               });
  return it == definitions.end() ? nullptr : &*it;
}

int normalizedQuarterTurns(int turns) noexcept {
  turns %= 4;
  if (turns < 0)
    turns += 4;
  return turns;
}

std::vector<Position>
constructionFootprint(const ConstructionPlacement &placement,
                      const ConstructionDefinition &definition) {
  const int rotation = normalizedQuarterTurns(placement.rotationQuarterTurns);
  const int width = rotation % 2 == 0 ? definition.width : definition.height;
  const int height = rotation % 2 == 0 ? definition.height : definition.width;
  std::vector<Position> footprint;
  footprint.reserve(static_cast<std::size_t>(width * height));
  for (int y = 0; y < height; ++y)
    for (int x = 0; x < width; ++x)
      footprint.push_back(
          {placement.origin.floor, placement.origin.x + x,
           placement.origin.y + y});
  return footprint;
}

std::vector<Position>
constructionFootprint(const ConstructionObjectView &object) {
  std::vector<Position> footprint;
  footprint.reserve(static_cast<std::size_t>(object.width) * object.height);
  for (int y = 0; y < object.height; ++y)
    for (int x = 0; x < object.width; ++x)
      footprint.push_back(
          {object.origin.floor, object.origin.x + x, object.origin.y + y});
  return footprint;
}

} // namespace hh::game::detail
