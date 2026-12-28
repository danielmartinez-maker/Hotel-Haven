#include "BuildToolCommands.h"

#include <algorithm>
#include <array>

namespace hh::client {
namespace {
using namespace hh::game;

RoomBlueprint roomBlueprintFor(Position position, std::size_t roomCount) {
  RoomBlueprint room;
  room.name =
      "Room " + std::to_string((position.floor + 1) * 100 + roomCount + 1);
  room.floor = position.floor;
  room.x = position.x;
  room.y = position.y;
  room.width = 6;
  room.height = 6;
  room.door = {position.floor, position.x + 2, position.y + 5};
  room.nightlyRate = 120;
  return room;
}

TileKind tileKindFor(Tool tool) {
  constexpr std::array<TileKind, 13> kinds = {
      TileKind::Empty,     TileKind::Empty,        TileKind::Floor,
      TileKind::Wall,      TileKind::Door,         TileKind::Entrance,
      TileKind::FrontDesk, TileKind::SupplyCloset, TileKind::Stairs,
      TileKind::Empty,     TileKind::Bathroom,     TileKind::StaffRoom,
      TileKind::Lobby};
  const auto index = static_cast<std::size_t>(tool);
  return index < kinds.size() ? kinds[index] : TileKind::Empty;
}

bool edgeTool(Tool tool) noexcept {
  return tool == Tool::ThinWall || tool == Tool::ThinDoor ||
         tool == Tool::RemoveThinWall;
}

// Whole tiles have always been built for this price.
constexpr std::int64_t tileCostCents = 500;
constexpr std::int64_t bedroomCostCents = 540000;
constexpr const char *nothingToRemove = "There is no furniture here to remove";
} // namespace

std::string toolName(Tool tool) {
  if (const auto type = furnitureType(tool); !type.empty())
    return std::string(hh::game::detail::constructionDefinition(type)->name);
  switch (tool) {
  case Tool::Bedroom: return "Guest room";
  case Tool::Floor: return "Floor";
  case Tool::Wall: return "Wall";
  case Tool::Door: return "Door";
  case Tool::Entrance: return "Guest entrance";
  case Tool::Desk: return "Reception desk";
  case Tool::Closet: return "Supply closet";
  case Tool::Stairs: return "Stairs";
  case Tool::Erase: return "Remove tile";
  case Tool::Bathroom: return "Bathroom";
  case Tool::StaffRoom: return "Staff room";
  case Tool::Lobby: return "Lobby";
  case Tool::ThinWall: return "Thin wall";
  case Tool::ThinDoor: return "Thin door";
  case Tool::RemoveThinWall: return "Remove thin wall";
  case Tool::RemoveFurniture: return "Remove furniture";
  default: return "Inspect";
  }
}

std::string_view furnitureType(Tool tool) noexcept {
  switch (tool) {
  case Tool::DoubleBed: return "double_bed";
  case Tool::SingleBed: return "single_bed";
  case Tool::Toilet: return "toilet";
  case Tool::Sink: return "sink";
  case Tool::Shower: return "shower";
  case Tool::Bath: return "bath";
  case Tool::Lamp: return "light";
  case Tool::Nightstand: return "nightstand";
  case Tool::WritingDesk: return "desk";
  case Tool::Chair: return "chair";
  case Tool::Plant: return "plant";
  default: return {};
  }
}

bool toolRotates(Tool tool) noexcept {
  return edgeTool(tool) || !furnitureType(tool).empty();
}

std::string rotationText(Tool tool, int quarterTurns) {
  if (!toolRotates(tool))
    return {};
  const auto turns = hh::game::detail::normalizedQuarterTurns(quarterTurns);
  if (!edgeTool(tool))
    return "Turned " + std::to_string(turns * 90) + " degrees";
  constexpr std::array<const char *, 4> sides{"North side", "East side",
                                              "South side", "West side"};
  return sides[static_cast<std::size_t>(turns)];
}

std::optional<ConstructionCommand>
constructionFor(const BuildTarget &target,
                const ConstructionSnapshot &construction) {
  ConstructionCommand command;
  if (edgeTool(target.tool)) {
    const auto side = static_cast<GridSide>(
        hh::game::detail::normalizedQuarterTurns(target.quarterTurns));
    const auto kind = target.tool == Tool::ThinWall   ? EdgeKind::Wall
                      : target.tool == Tool::ThinDoor ? EdgeKind::Door
                                                      : EdgeKind::Open;
    command.edges.push_back({edgeForSide(target.position, side), kind});
    return command;
  }
  if (const auto type = furnitureType(target.tool); !type.empty()) {
    command.placements.push_back(
        {std::string(type), target.position, target.quarterTurns});
    return command;
  }
  if (target.tool == Tool::RemoveFurniture) {
    for (const auto &object : construction.objects) {
      const auto cells = hh::game::detail::constructionFootprint(object);
      if (std::find(cells.begin(), cells.end(), target.position) !=
          cells.end()) {
        command.removeObjectIds.push_back(object.id);
        break;
      }
    }
    return command;
  }
  return std::nullopt;
}

BuildCheck previewBuildTool(const SimulationEconomyBridge &simulation,
                            const BuildTarget &target,
                            const ConstructionSnapshot &construction) {
  const auto &physical = simulation.physicalSimulation();
  if (const auto command = constructionFor(target, construction)) {
    if (*command == ConstructionCommand{})
      return {false, nothingToRemove};
    const auto preview = physical.previewConstruction(*command);
    return {preview.valid, preview.message, preview.costCents};
  }
  const bool bedroom = target.tool == Tool::Bedroom;
  const auto result =
      bedroom ? physical.previewBuildFurnishedRoom(
                    roomBlueprintFor(target.position, target.roomCount))
              : physical.previewBuildTile(target.position,
                                          tileKindFor(target.tool));
  return {result.ok, result.message,
          bedroom ? bedroomCostCents : tileCostCents};
}

BuildCheck applyBuildTool(SimulationEconomyBridge &simulation,
                          const BuildTarget &target,
                          const ConstructionSnapshot &construction) {
  if (const auto command = constructionFor(target, construction)) {
    if (*command == ConstructionCommand{})
      return {false, nothingToRemove};
    const auto result = simulation.executeConstruction(*command);
    return {result.ok, result.message, result.costCents};
  }
  const bool bedroom = target.tool == Tool::Bedroom;
  const auto result =
      bedroom ? simulation.buildFurnishedRoom(
                    roomBlueprintFor(target.position, target.roomCount))
              : simulation.buildTile(target.position, tileKindFor(target.tool));
  return {result.ok, result.message,
          bedroom ? bedroomCostCents : tileCostCents, result.id};
}

} // namespace hh::client
