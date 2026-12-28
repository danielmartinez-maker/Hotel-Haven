#include "hh/game/BuildJobs.h"
#include "hh/game/Construction.h"
#include "hh/game/GuestStay.h"
#include "hh/game/Simulation.h"
#include "hh/game/SimulationEconomyBridge.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace hh::game;

namespace {
void require(bool value, const std::string &message) {
  if (!value)
    throw std::runtime_error(message);
}
void expect(const ConstructionResult &result, const char *what) {
  require(result.ok, std::string(what) + ": " + result.message);
}

ConstructionCommand box(int left, int top, int right, int bottom) {
  ConstructionCommand command;
  const auto wall = [&](Position tile, GridSide side) {
    command.edges.push_back({edgeForSide(tile, side), EdgeKind::Wall});
  };
  for (int x = left; x <= right; ++x) {
    wall({0, x, top}, GridSide::North);
    wall({0, x, bottom}, GridSide::South);
  }
  for (int y = top; y <= bottom; ++y) {
    wall({0, left, y}, GridSide::West);
    wall({0, right, y}, GridSide::East);
  }
  return command;
}
ConstructionCommand edge(Position tile, GridSide side, EdgeKind kind) {
  ConstructionCommand command;
  command.edges.push_back({edgeForSide(tile, side), kind});
  return command;
}
ConstructionCommand furnish(int x, int y) {
  ConstructionCommand command;
  command.placements = {{"double_bed", {0, x, y}},
                        {"toilet", {0, x + 3, y}},
                        {"sink", {0, x + 3, y + 1}},
                        {"shower", {0, x + 3, y + 2}},
                        {"light", {0, x, y + 3}}};
  return command;
}

// A floor of a hotel with reception but no rooms.
Simulation openPlan(std::uint64_t seed = 1) {
  Simulation sim(seed, 20, 12, 1);
  for (int y = 0; y < 12; ++y)
    for (int x = 0; x < 20; ++x)
      require(sim.buildTile({0, x, y}, x == 0 && y == 0 ? TileKind::Entrance
                                       : x == 2 && y == 0
                                           ? TileKind::FrontDesk
                                       : x == 4 && y == 0
                                           ? TileKind::SupplyCloset
                                           : TileKind::Floor)
                  .ok,
              "open plan");
  return sim;
}
// Room at x 5-8, y 4-7 with its door on the north side of (7, 4).
EntityId playerRoom(Simulation &sim) {
  expect(sim.executeConstruction(box(5, 4, 8, 7)), "walls");
  expect(sim.executeConstruction(edge({0, 7, 4}, GridSide::North,
                                      EdgeKind::Door)),
         "door");
  expect(sim.executeConstruction(furnish(5, 4)), "furniture");
  return sim.view().rooms.front().id;
}
RoomView room(const Simulation &sim, EntityId id) {
  for (const auto &candidate : sim.view().rooms)
    if (candidate.id == id)
      return candidate;
  throw std::runtime_error("room not found");
}
void staff(Simulation &sim) {
  require(sim.hireStaff({"Desk", PersonKind::Receptionist, 0, 0, 20}).ok &&
              sim.hireStaff({"Clean", PersonKind::Housekeeper, 0, 0, 18}).ok &&
              sim.loadDefinitions(R"({"baseDemand":100})").ok,
          "staff");
}

void refused(Simulation &sim, const ConstructionCommand &command,
             const std::string &message, const char *why) {
  const auto before = sim.save();
  const auto preview = sim.previewConstruction(command);
  const auto result = sim.executeConstruction(command);
  require(!preview.valid && !result.ok, std::string("accepted: ") + why);
  require(message.empty() || result.message == message,
          std::string(why) + " said: " + result.message);
  require(preview.message == result.message, "preview and build disagree");
  require(sim.save() == before, std::string("left a mark: ") + why);
}

void walls_make_a_room_that_says_what_is_missing() {
  auto sim = openPlan();
  require(sim.view().rooms.empty(), "open plan already had rooms");
  expect(sim.executeConstruction(box(5, 4, 8, 7)), "walls");
  auto view = sim.view();
  require(view.rooms.size() == 1, "walls did not make a room");
  const auto id = view.rooms.front().id;
  auto now = room(sim, id);
  require(!now.prefab && now.tiles.size() == 16 && now.x == 5 && now.y == 4 &&
              now.width == 4 && now.height == 4 &&
              now.status == RoomStatus::Incomplete,
          "enclosed room is described wrongly");
  require(now.diagnostics ==
              (std::vector<std::string>{
                  "Missing a bed", "Missing a toilet", "Missing a sink",
                  "Missing a shower or bath", "Missing a light",
                  "Missing a door entrance", "Room is unreachable"}),
          "empty room did not list everything it needs");
  expect(sim.executeConstruction(
             edge({0, 7, 4}, GridSide::North, EdgeKind::Door)),
         "door");
  now = room(sim, id);
  require(now.reachable && now.door == Position{0, 7, 4}, "door did not open the room");
  expect(sim.executeConstruction(furnish(5, 4)), "furniture");
  now = room(sim, id);
  require(now.diagnostics.empty() && now.status == RoomStatus::VacantReady &&
              now.beds == 1 && now.capacity == 2 && now.baths == 1,
          "finished room is not for sale");
}

void prices_and_materials() {
  auto sim = openPlan();
  const auto cash = sim.view().economy.cashCents;
  expect(sim.executeConstruction(box(5, 4, 8, 7)), "walls");
  require(cash - sim.view().economy.cashCents == 16 * 500, "wall price");
  expect(sim.executeConstruction(
             edge({0, 7, 4}, GridSide::North, EdgeKind::Door)),
         "door");
  require(cash - sim.view().economy.cashCents == 16 * 500 + 1500, "door price");
  refused(sim, edge({0, 7, 4}, GridSide::North, EdgeKind::Door),
          "Nothing would change", "a door that is already there");
  const auto needed = detail::constructionMaterialsFor(box(5, 4, 8, 7));
  require(needed.lumber == 16 && needed.drywall == 16, "wall materials");
}

void guests_stay_in_a_player_built_room() {
  auto sim = openPlan(7);
  const auto id = playerRoom(sim);
  staff(sim);
  bool slept = false;
  // Long enough for any guest type to finish a stay.
  for (int hour = 0; hour < 12 * 24; ++hour) {
    sim.step(3600);
    const auto view = sim.view();
    for (const auto &person : view.people)
      if (person.kind == PersonKind::Guest &&
          person.state == PersonState::Sleeping)
        slept = true;
    if (hour % 5 == 0)
      sim = Simulation::load(sim.save());
    require(hour % 5 != 0 || Simulation::load(sim.save()).save() == sim.save(),
            "a stay in a player-built room did not save");
  }
  const auto view = sim.view();
  require(slept, "nobody slept in the room");
  require(view.economy.completedStays > 0 && view.economy.revenueCents > 0,
          "the room never earned anything");
  require(room(sim, id).diagnostics.empty(), "use broke the room");
}

void furniture_must_be_reachable() {
  auto sim = openPlan();
  const auto id = playerRoom(sim);
  // Fence the shower in behind furniture at (7, 6) and (7, 7), (8, 7).
  ConstructionCommand fence;
  fence.placements = {{"nightstand", {0, 7, 6}}, {"nightstand", {0, 8, 7}}};
  expect(sim.executeConstruction(fence), "fence");
  const auto now = room(sim, id);
  require(now.status == RoomStatus::Incomplete &&
              now.diagnostics ==
                  std::vector<std::string>{"Required object is unreachable"},
          "a walled-in shower still counted");
}

void split_and_merge_keep_identity_and_services() {
  auto sim = openPlan();
  expect(sim.executeConstruction(box(5, 4, 9, 7)), "walls");
  const auto id = sim.view().rooms.front().id;
  ConstructionCommand divider;
  for (int y = 4; y <= 7; ++y)
    divider.edges.push_back(
        {edgeForSide({0, 6, y}, GridSide::East), EdgeKind::Wall});
  expect(sim.executeConstruction(divider), "divider");
  require(sim.view().rooms.size() == 2, "divider did not split the room");
  require(room(sim, id).x == 7 && room(sim, id).tiles.size() == 12,
          "the larger half lost its identity");
  require(Simulation::load(sim.save()).save() == sim.save(), "split save");
  for (auto &change : divider.edges)
    change.kind = EdgeKind::Open;
  expect(sim.executeConstruction(divider), "merge");
  require(sim.view().rooms.size() == 1 && room(sim, id).tiles.size() == 20,
          "merge did not keep the older room");
  // The save checks that every room and only rooms are known to housekeeping.
  require(Simulation::load(sim.save()).save() == sim.save(), "merge save");
  expect(sim.executeConstruction(
             edge({0, 5, 4}, GridSide::North, EdgeKind::Open)),
         "opening");
  require(sim.view().rooms.empty(), "an open area is still a room");
  require(Simulation::load(sim.save()).save() == sim.save(), "opened save");
}

void rooms_in_use_cannot_be_changed() {
  auto sim = openPlan(9);
  const auto id = playerRoom(sim);
  const auto bed = [&] {
    for (const auto &object : sim.constructionSnapshot().objects)
      if (object.typeId == "double_bed")
        return object.id;
    return EntityId{};
  }();
  staff(sim);
  for (int hour = 0; hour < 72 && room(sim, id).reservationId == 0; ++hour)
    sim.step(3600);
  require(room(sim, id).reservationId != 0, "room was never booked");
  ConstructionCommand removeBed;
  removeBed.removeObjectIds = {bed};
  refused(sim, removeBed, "Occupied or reserved room cannot be altered",
          "taking the bed from a booked room");
  const std::string protectedRoom =
      "Room geometry cannot invalidate an occupied or reserved room";
  refused(sim, edge({0, 5, 4}, GridSide::North, EdgeKind::Open), protectedRoom,
          "opening a booked room");
  refused(sim, edge({0, 7, 4}, GridSide::North, EdgeKind::Wall), protectedRoom,
          "walling up a booked room");
  ConstructionCommand split;
  for (int y = 4; y <= 7; ++y)
    split.edges.push_back(
        {edgeForSide({0, 7, y}, GridSide::West), EdgeKind::Wall});
  refused(sim, split, "", "splitting a booked room");
  const auto before = sim.save();
  require(!sim.buildTile({0, 6, 6}, TileKind::Wall).ok && sim.save() == before,
          "a solid wall was built inside a booked room");
  require(!sim.removeRoom(id).ok, "a booked room was removed");
}

void nobody_gets_walled_in() {
  auto sim = openPlan();
  require(sim.hireStaff({"Pat", PersonKind::Maintenance, 0, 0, 20}).ok, "hire");
  // The entrance is a corner tile where new staff stand.
  const std::string cutOff = "That would cut people, reception or supplies off "
                             "from the entrance";
  refused(sim, box(2, 0, 2, 0), cutOff, "walling in reception");
  refused(sim, box(4, 0, 4, 0), cutOff, "walling in supplies");
  ConstructionCommand seal;
  seal.edges = {{edgeForSide({0, 0, 0}, GridSide::East), EdgeKind::Wall},
                {edgeForSide({0, 0, 0}, GridSide::South), EdgeKind::Wall}};
  refused(sim, seal, cutOff, "walling up the entrance");
}

void bad_walls_are_refused() {
  Simulation sim(1, 12, 12, 1);
  require(sim.buildTile({0, 0, 0}, TileKind::Entrance).ok, "entrance");
  for (int x = 1; x < 12; ++x)
    require(sim.buildTile({0, x, 0}, TileKind::Floor).ok, "corridor");
  require(sim.buildFurnishedRoom({"101", 0, 3, 1, 5, 5, {0, 4, 1}, 1, 1, 100})
              .ok,
          "prefab");
  refused(sim, edge({0, 9, 9}, GridSide::North, EdgeKind::Wall),
          "Build floor beside a wall or door first", "a wall in thin air");
  refused(sim, edge({0, 5, 3}, GridSide::North, EdgeKind::Wall),
          "Furnished rooms keep their own layout", "a wall through a prefab");
  ConstructionCommand outside;
  outside.edges.push_back({{0, 40, 0, EdgeAxis::Vertical}, EdgeKind::Wall});
  refused(sim, outside, "Wall or door is outside the property",
          "a wall off the property");
  auto twice = edge({0, 9, 0}, GridSide::East, EdgeKind::Wall);
  twice.edges.push_back({twice.edges.front().edge, EdgeKind::Door});
  refused(sim, twice, "Wall or door change is invalid", "one wall twice");

  auto open = openPlan();
  ConstructionCommand bed;
  bed.placements.push_back({"double_bed", {0, 8, 8}});
  expect(open.executeConstruction(bed), "bed");
  refused(open, edge({0, 8, 8}, GridSide::East, EdgeKind::Wall),
          "A wall or door would cut through furniture", "a wall through a bed");
  require(!open.buildTile({0, 8, 8}, TileKind::Empty).ok,
          "the floor went from under a bed");
}

void walking_goes_around_walls_and_through_doors() {
  auto sim = openPlan();
  staff(sim);
  // Only the door on row 11 leads past the wall between columns 5 and 6.
  ConstructionCommand wall;
  for (int y = 0; y < 12; ++y)
    wall.edges.push_back({edgeForSide({0, 5, y}, GridSide::East),
                          y == 11 ? EdgeKind::Door : EdgeKind::Wall});
  expect(sim.executeConstruction(wall), "divider");
  // The left part is open to the special tiles, so only the right is a room
  // candidate, and it touches the edge of the property.
  require(sim.view().rooms.empty(), "half a building became a room");
  expect(sim.executeConstruction(box(10, 4, 13, 7)), "walls");
  expect(sim.executeConstruction(
             edge({0, 12, 4}, GridSide::North, EdgeKind::Door)),
         "door");
  expect(sim.executeConstruction(furnish(10, 4)), "furniture");
  Position last{0, 0, 0};
  bool passedDoor = false;
  for (int second = 0; second < 40 * 3600; ++second) {
    sim.step(1);
    for (const auto &person : sim.view(false).people)
      if (person.kind == PersonKind::Guest && person.partyIndex == 0) {
        if (last.x == 5 && person.position.x == 6) {
          require(person.position.y == 11, "a guest walked through a wall");
          passedDoor = true;
        }
        last = person.position;
      }
    if (passedDoor)
      return;
  }
  throw std::runtime_error("no guest ever used the door");
}

void staff_build_walls_with_materials() {
  auto sim = openPlan();
  require(sim.hireStaff({"Pat", PersonKind::Maintenance, 0, 23, 20}).ok,
          "hire");
  BuildPlan plan;
  plan.construction = box(5, 4, 8, 7);
  plan.construction.edges[2].kind = EdgeKind::Door;
  const auto queued = sim.queueBuild(plan);
  require(queued.ok, "queue: " + queued.message);
  refused(sim, edge({0, 5, 4}, GridSide::North, EdgeKind::Door),
          "Another build job is working on this wall", "a wall being built");
  sim.step(60);
  require(sim.view().rooms.empty(), "walls appeared without materials");
  require(Simulation::load(sim.save()).save() == sim.save(), "queued save");
  require(sim.addConstructionMaterials({40, 40, 0, 0, 10}).ok, "materials");
  sim.step(3600);
  const auto snapshot = sim.constructionSnapshot();
  require(snapshot.buildJobs.front().state == BuildJobState::Completed &&
              snapshot.edges.size() == 16 && sim.view().rooms.size() == 1,
          "staff did not finish the walls: " +
              snapshot.buildJobs.front().blockedReason);
}

void damaged_buildings_are_refused() {
  auto sim = openPlan();
  playerRoom(sim);
  const auto saved = sim.save();
  const auto refuse = [&](const std::string &from, const std::string &to,
                          const char *what) {
    auto broken = saved;
    const auto at = broken.find(from, broken.find("ROOM_TOPOLOGY "));
    require(at != std::string::npos && from.size() == to.size(), "fixture");
    broken.replace(at, from.size(), to);
    try {
      (void)Simulation::load(broken);
    } catch (const std::invalid_argument &) {
      return;
    }
    throw std::runtime_error(std::string("accepted ") + what);
  };
  const auto id = std::to_string(sim.view().rooms.front().id);
  refuse(" 0 5 4 0 1", " 0 5 4 0 0", "a missing wall");
  refuse(" 0 5 4 0 1", " 0 5 4 0 7", "an unknown wall");
  refuse("\n" + id + " 5 4", "\n" + id + " 1 9", "a room without walls");
}

void older_saves_gain_rooms_and_keep_walkable_furniture() {
  auto sim = openPlan();
  // Solid walls, as version 13 could build them.
  for (int x = 5; x <= 9; ++x)
    for (int y = 4; y <= 8; ++y)
      if (x == 5 || x == 9 || y == 4 || y == 8)
        require(sim.buildTile({0, x, y}, x == 7 && y == 4 ? TileKind::Door
                                                          : TileKind::Wall)
                    .ok,
                "solid walls");
  require(sim.view().rooms.size() == 1, "solid walls did not make a room");
  const auto rebuilt = Simulation::load(sim.save());
  require(rebuilt.save() == sim.save(), "solid-wall room did not save");
  // Recreate the old hotel: same map, no knowledge of the room.
  Simulation old(1, 20, 12, 1);
  auto bare = old.save();
  bare.erase(bare.find("GUEST_STAYS "));
  bare.replace(0, 8, "HHGS 13 ");
  auto tiles = [](const std::string &save) {
    std::size_t start = 0;
    for (int line = 0; line < 2; ++line)
      start = save.find('\n', start) + 1;
    return std::pair{start, save.find('\n', start)};
  };
  const auto [from, fromEnd] = tiles(sim.save());
  const auto [to, toEnd] = tiles(bare);
  bare.replace(to, toEnd - to, sim.save().substr(from, fromEnd - from));
  const auto migrated = Simulation::load(bare).view();
  require(migrated.rooms.size() == 1 &&
              migrated.rooms.front().status == RoomStatus::Incomplete &&
              !migrated.rooms.front().prefab,
          "an old enclosed space did not become an unfinished room");
}

void test_build_saves_are_named() {
  try {
    (void)Simulation::load("HHGS 11 1 20 12 1 0 0");
  } catch (const std::invalid_argument &error) {
    require(std::string(error.what()).find("test builds cannot be opened") !=
                std::string::npos,
            "the message does not say which saves are unsupported");
    return;
  }
  throw std::runtime_error("a damaged version 11 save loaded");
}

void bridge_sells_player_rooms() {
  auto bridge = SimulationEconomyBridge::tutorial(3);
  for (int x = 14; x <= 17; ++x)
    for (int y = 4; y <= 7; ++y)
      require(bridge.buildTile({0, x, y}, TileKind::Floor).ok, "floor");
  const auto before = bridge.view();
  auto walls = box(14, 4, 17, 7);
  for (auto &change : walls.edges)
    if (change.edge == edgeForSide({0, 16, 7}, GridSide::South))
      change.kind = EdgeKind::Door;
  expect(bridge.executeConstruction(walls), "walls");
  expect(bridge.executeConstruction(furnish(14, 4)), "furniture");
  const auto after = bridge.view();
  require(after.rooms.size() == before.rooms.size() + 1 &&
              after.rooms.back().status == RoomStatus::VacantReady,
          "bridge room is not for sale");
  bridge.step(86400);
  require(bridge.financialSnapshot().economics.reconciled, "ledger");
}
} // namespace

int main() {
  int failures = 0;
  const auto run = [&](const char *name, void (*test)()) {
    try {
      test();
      std::cout << "PASS " << name << '\n';
    } catch (const std::exception &error) {
      std::cout << "FAIL " << name << ": " << error.what() << '\n';
      ++failures;
    }
  };
#define RUN(test) run(#test, test)
  RUN(walls_make_a_room_that_says_what_is_missing);
  RUN(prices_and_materials);
  RUN(guests_stay_in_a_player_built_room);
  RUN(furniture_must_be_reachable);
  RUN(split_and_merge_keep_identity_and_services);
  RUN(rooms_in_use_cannot_be_changed);
  RUN(nobody_gets_walled_in);
  RUN(bad_walls_are_refused);
  RUN(walking_goes_around_walls_and_through_doors);
  RUN(staff_build_walls_with_materials);
  RUN(damaged_buildings_are_refused);
  RUN(older_saves_gain_rooms_and_keep_walkable_furniture);
  RUN(test_build_saves_are_named);
  RUN(bridge_sells_player_rooms);
  return failures ? 1 : 0;
}
