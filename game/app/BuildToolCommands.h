#pragma once

#include "BuildTool.h"
#include "hh/game/BuildJobs.h"
#include "hh/game/Construction.h"
#include "hh/game/SimulationEconomyBridge.h"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

// Turns "this tool, on this tile, turned this way" into game commands. Free of
// any window or graphics code so it can be tested on every platform.
namespace hh::client {

[[nodiscard]] std::string toolName(Tool tool);
// The catalogue type a furniture tool places; empty for every other tool.
[[nodiscard]] std::string_view furnitureType(Tool tool) noexcept;
[[nodiscard]] bool toolRotates(Tool tool) noexcept;
// "north side", "turned 90 degrees"; empty for tools that do not rotate.
[[nodiscard]] std::string rotationText(Tool tool, int quarterTurns);

struct BuildTarget {
  Tool tool{Tool::Inspect};
  hh::game::Position position;
  int quarterTurns{};
  std::size_t roomCount{};
};

// The construction a thin wall, door or furniture tool stands for. Nothing for
// tools that build whole tiles or rooms.
[[nodiscard]] std::optional<hh::game::ConstructionCommand>
constructionFor(const BuildTarget &target,
                const hh::game::ConstructionSnapshot &construction);

struct BuildCheck {
  bool ok{};
  std::string message;
  std::int64_t costCents{};
  hh::game::EntityId id{};
};
[[nodiscard]] BuildCheck
previewBuildTool(const hh::game::SimulationEconomyBridge &simulation,
                 const BuildTarget &target,
                 const hh::game::ConstructionSnapshot &construction);
[[nodiscard]] BuildCheck
applyBuildTool(hh::game::SimulationEconomyBridge &simulation,
               const BuildTarget &target,
               const hh::game::ConstructionSnapshot &construction);

} // namespace hh::client
