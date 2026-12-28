#include "hh/game/Simulation.h"
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace hh::game;
static void require(bool v, const char *m) {
  if (!v)
    throw std::runtime_error(m);
}
static std::string with_save_version(std::string save, int version) {
  const auto end = save.find(' ', 5);
  if (!save.starts_with("HHGS ") || end == std::string::npos)
    throw std::runtime_error("save fixture has no version token");
  save.replace(5, end - 5, std::to_string(version));
  return save;
}
static const RoomView &room(const SimulationView &v, EntityId id) {
  for (auto &r : v.rooms)
    if (r.id == id)
      return r;
  throw std::runtime_error("room missing");
}

static std::vector<std::string> splitSaveLines(const std::string &encoded) {
  std::vector<std::string> lines;
  std::istringstream input(encoded);
  for (std::string line; std::getline(input, line);)
    lines.push_back(std::move(line));
  return lines;
}

static std::string joinSaveLines(const std::vector<std::string> &lines) {
  std::ostringstream output;
  for (const auto &line : lines)
    output << line << '\n';
  return output.str();
}

static std::size_t roomLine(const std::vector<std::string> &lines,
                            const RoomView &roomView) {
  const std::string prefix =
      std::to_string(roomView.id) + " \"" + roomView.name + "\" ";
  for (std::size_t index = 0; index < lines.size(); ++index)
    if (lines[index].rfind(prefix, 0) == 0)
      return index;
  throw std::runtime_error("serialized room record missing");
}

static std::vector<std::string> whitespaceTokens(const std::string &line) {
  std::vector<std::string> tokens;
  std::istringstream input(line);
  for (std::string token; input >> token;)
    tokens.push_back(std::move(token));
  return tokens;
}

static std::string joinTokens(const std::vector<std::string> &tokens) {
  std::ostringstream output;
  for (std::size_t index = 0; index < tokens.size(); ++index) {
    if (index)
      output << ' ';
    output << tokens[index];
  }
  return output.str();
}

static void requireSimulationLoadRejected(const std::string &encoded,
                                          const char *message) {
  bool rejected = false;
  try {
    (void)Simulation::load(encoded);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, message);
}

static void oversized_time_advance_is_rejected_before_iteration() {
  bool rejected = false;
  try {
    Simulation simulation(2, 8, 8, 1);
    simulation.step(32.0 * 86400.0);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected,
          "simulation accepted a single time advance beyond the execution budget");
}

static void map_dimensions_must_fit_internal_index_space() {
  bool rejected = false;
  try {
    (void)Simulation(3, INT_MAX, INT_MAX, INT_MAX);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected,
          "map dimensions exceeding internal index space were accepted");

  Simulation benchmarkSized(3, 512, 10, 1);
  const auto view = benchmarkSized.view();
  require(view.width == 512 && view.height == 10 && view.floors == 1,
          "existing 512-wide deterministic benchmark size was rejected");

  for (const auto dimensions :
       std::array<std::array<int, 3>, 3>{{{513, 10, 1},
                                          {10, 513, 1},
                                          {10, 10, 65}}}) {
    rejected = false;
    try {
      (void)Simulation(3, dimensions[0], dimensions[1], dimensions[2]);
    } catch (const std::invalid_argument &) {
      rejected = true;
    }
    require(rejected,
            "constructor accepted a world that persisted saves cannot reload");
  }
}

static void construction_and_routes() {
  Simulation s(4, 12, 10, 1);
  require(!s.buildTile({0, -1, 0}, TileKind::Floor), "bounds accepted");
  require(!s.buildFurnishedRoom({"bad", 0, 2, 2, 4, 4, {0, 1, 1}, 1, 1, 100}),
          "door outside room accepted");
  for (int x = 0; x <= 3; ++x)
    require(
        s.buildTile({0, x, 0}, x == 0 ? TileKind::Entrance : TileKind::Floor)
            .ok,
        "corridor");
  auto r = s.buildFurnishedRoom({"101", 0, 2, 1, 4, 4, {0, 2, 1}, 1, 1, 120});
  require(r.ok, "valid room rejected");
  require(s.isReachable({0, 0, 0}, {0, 2, 1}), "room not reachable");
  require(room(s.view(), r.id).beds == 1 && room(s.view(), r.id).baths == 1,
          "not furnished");
}

static void repeated_navigation_queries_preserve_topology() {
  Simulation s(401, 12, 10, 1);
  for (int x = 0; x < 6; ++x)
    require(s.buildTile({0, x, 0}, x == 0 ? TileKind::Entrance
                                           : TileKind::Floor)
                .ok,
            "navigation corridor build failed");
  const auto roomId = s.buildFurnishedRoom(
      {"101", 0, 2, 1, 3, 3, {0, 2, 1}, 1, 1, 120});
  require(roomId.ok, "navigation room build failed");

  for (int repeat = 0; repeat < 64; ++repeat)
    require(s.isReachable({0, 0, 0}, {0, 2, 1}),
            "repeated reachable query changed topology");
  require(s.buildTile({0, 1, 0}, TileKind::Wall).ok,
          "navigation blocker build failed");
  for (int repeat = 0; repeat < 64; ++repeat)
    require(!s.isReachable({0, 0, 0}, {0, 2, 1}),
            "repeated unreachable query ignored topology mutation");
  require(s.buildTile({0, 1, 0}, TileKind::Floor).ok,
          "navigation blocker removal failed");
  require(s.isReachable({0, 0, 0}, {0, 2, 1}),
          "navigation route did not recover after mutation");
}

static void indexed_actor_mutations_preserve_deterministic_state() {
  auto a = Simulation::tutorial(402);
  require(a.loadDefinitions(R"({"baseDemand":100})").ok,
          "actor-index definitions rejected");
  a.step(2 * 3600);

  const auto extra =
      a.hireStaff({"Index Worker", PersonKind::Housekeeper, 0, 0, 20});
  require(extra.ok, "actor-index worker hire failed");
  EntityId maintenance = 0;
  for (const auto &person : a.view().people)
    if (person.kind == PersonKind::Maintenance) {
      maintenance = person.id;
      break;
    }
  require(maintenance != 0 && a.fireStaff(maintenance).ok,
          "actor-index worker dismissal failed");

  auto b = Simulation::load(a.save());
  a.step(6 * 3600);
  b.step(6 * 3600);
  require(a.save() == b.save(),
          "actor indexes changed state after hire, dismissal, and reload");
}

static void tutorial_contains_explicit_lobby_space() {
  const auto tutorial = Simulation::tutorial(40).view();
  bool lobby = false;
  for (const auto &tile : tutorial.tiles)
    lobby |= tile.kind == TileKind::Lobby;
  require(lobby, "starter property has no explicit lobby space");
}

static void construction_is_atomic_and_budget_limited() {
  Simulation s(5, 30, 30, 1);
  require(s.buildTile({0, 0, 0}, TileKind::Entrance).ok,
          "budget test entrance build failed");
  require(!s.buildTile({0, 1, 0}, TileKind::Entrance),
          "multiple main entrances were accepted");
  const auto before = s.view();
  const auto tooExpensive =
      s.buildFurnishedRoom({"Grand", 0, 1, 1, 20, 20, {0, 1, 1}, 1, 1, 200});
  require(!tooExpensive, "unaffordable room construction was accepted");
  const auto after = s.view();
  require(after.rooms.empty() && after.tiles.size() == before.tiles.size() &&
              after.economy.cashCents == before.economy.cashCents &&
              after.economy.constructionCostCents ==
                  before.economy.constructionCostCents,
          "rejected room construction partially mutated the hotel");
}

static void operational_infrastructure_cannot_strand_service() {
  Simulation incomplete(6, 12, 10, 1);
  for (int x = 0; x < 5; ++x)
    require(
        incomplete
            .buildTile({0, x, 0}, x == 0 ? TileKind::Entrance : TileKind::Floor)
            .ok,
        "infrastructure test corridor build failed");
  require(incomplete
              .buildFurnishedRoom({"101", 0, 2, 1, 3, 3, {0, 2, 1}, 1, 1, 100})
              .ok,
          "infrastructure test room build failed");
  require(incomplete.loadDefinitions(R"({"baseDemand":100})").ok,
          "infrastructure test definitions rejected");
  incomplete.step(15 * 3600);
  require(incomplete.view().reservations.empty(),
          "hotel without reception accepted bookings");

  auto activeDesk = Simulation::tutorial(35);
  require(activeDesk.loadDefinitions(R"({"baseDemand":100})").ok,
          "active-desk test definitions rejected");
  activeDesk.step(3601);
  require(!activeDesk.buildTile({0, 2, 8}, TileKind::Floor),
          "active reception desk was removed during guest service");

  auto activeCloset = Simulation::tutorial(36);
  require(activeCloset.requestClean(activeCloset.view().rooms.front().id).ok,
          "active-closet test cleaning request failed");
  require(!activeCloset.buildTile({0, 7, 8}, TileKind::Floor),
          "supply closet was removed from an active turnover route");
}

static void turnover_resources_and_accounts() {
  auto s = Simulation::tutorial(9);
  auto initial = s.view().economy.cashCents;
  s.step(5 * 86400.0);
  auto v = s.view();
  require(!v.reservations.empty(), "no demand/reservations");
  require(v.economy.revenueCents > 0, "no revenue");
  require(v.economy.payrollCents > 0, "no payroll");
  require(!v.reviews.empty(), "no guest reviews");
  require(v.economy.cashCents != initial, "cash did not change");
  bool sawGuest = false;
  for (auto &p : v.people)
    sawGuest |= p.kind == PersonKind::Guest;
  require(sawGuest, "no actual guests");

  auto dry = Simulation::tutorial(10);
  require(
      dry.loadDefinitions(
             R"({"initialLinen":0,"initialTowels":0,"initialAmenities":0,"initialChemicals":0})")
          .ok,
      "definitions rejected");
  auto target = dry.view().rooms.front().id;
  require(dry.requestClean(target).ok, "clean request rejected");
  dry.step(3600);
  auto d = dry.view();
  bool blocked = false;
  for (auto &t : d.tasks)
    blocked |= t.status == TaskStatus::Blocked && !t.blockedReason.empty();
  require(blocked, "resource shortage did not visibly block turnover");
}

static void deterministic_save_continuation() {
  auto a = Simulation::tutorial(1234);
  a.step(100000);
  auto data = a.save();
  auto b = Simulation::load(data);
  a.step(200000);
  b.step(200000);
  require(a.save() == b.save(), "loaded continuation diverged");
  auto c = Simulation::tutorial(1234);
  c.step(300000);
  require(a.save() == c.save(), "step partition changed deterministic result");
}

static void layout_has_consequences() {
  auto make = [](bool closetNear) {
    Simulation s(88, 32, 12, 1);
    for (int x = 0; x < 29; ++x)
      s.buildTile({0, x, 5}, x == 0 ? TileKind::Entrance : TileKind::Floor);
    s.buildTile({0, closetNear ? 3 : 28, 5}, TileKind::SupplyCloset);
    auto r = s.buildFurnishedRoom({"101", 0, 3, 6, 5, 5, {0, 3, 6}, 1, 1, 120});
    require(r.ok, "layout room build");
    require(s.hireStaff({"Cleaner", PersonKind::Housekeeper, 0, 0, 18}).ok,
            "hire");
    require(s.requestClean(r.id).ok, "clean request");
    return s;
  };
  auto near = make(true), far = make(false);
  near.step(1970);
  far.step(1970);
  auto n = near.view(), f = far.view();
  require(n.rooms.size() == f.rooms.size() &&
              n.people.size() == f.people.size(),
          "layouts not equivalent capacity");
  require(room(n, n.rooms.front().id).status == RoomStatus::VacantReady,
          "near layout did not complete");
  require(room(f, f.rooms.front().id).status != RoomStatus::VacantReady,
          "long supply route had no completion penalty");
}

struct LayoutOutcome {
  std::int64_t guestTravelSeconds{};
  std::int64_t guestWaitSeconds{};
  double guestSatisfaction{};
  double launchCohortReputation{};
  double finalReputation{};
  int completedStays{};
  int walkedRelocations{};
  std::int64_t revenueCents{};
  std::int64_t payrollCents{};
  std::int64_t supplyCostCents{};
  std::int64_t utilityCostCents{};
  std::int64_t operatingProfitCents{};
};

static LayoutOutcome run_layout_campaign(bool efficient) {
  Simulation s(89, 512, 10, 1);
  for (int x = 0; x < 512; ++x)
    require(
        s.buildTile({0, x, 0}, x == 0 ? TileKind::Entrance : TileKind::Floor)
            .ok,
        "layout benchmark corridor build failed");
  require(s.buildTile({0, efficient ? 2 : 510, 0}, TileKind::FrontDesk).ok,
          "layout benchmark desk build failed");
  require(s.buildTile({0, efficient ? 50 : 509, 0}, TileKind::SupplyCloset).ok,
          "layout benchmark closet build failed");
  for (int roomIndex = 0; roomIndex < 6; ++roomIndex) {
    const int x = 4 + roomIndex * 8;
    require(s.buildFurnishedRoom({std::to_string(101 + roomIndex),
                                  0,
                                  x,
                                  1,
                                  3,
                                  3,
                                  {0, x, 1},
                                  1,
                                  1,
                                  140})
                .ok,
            "layout benchmark room build failed");
  }
  // Keep the six-room benchmark economically viable at unsaturated demand.
  // Higher fixed wages force demand into saturation, which masks the layout
  // throughput signal this acceptance test is meant to measure.
  require(s.hireStaff({"Desk", PersonKind::Receptionist, 9, 23, 16}).ok,
          "layout benchmark receptionist hire failed");
  require(s.hireStaff({"Rooms", PersonKind::Housekeeper, 8, 20, 14}).ok,
          "layout benchmark housekeeper hire failed");
  for (const auto &room : s.view().rooms)
    require(s.setRoomRate(room.id, 50).ok,
            "layout benchmark launch rate rejected");
  require(
      s.loadDefinitions(
           R"({"baseDemand":100,"roomConditionLossPerDay":0,"initialLinen":200,"initialTowels":400,"initialAmenities":200,"initialChemicals":200})")
          .ok,
      "layout benchmark definitions rejected");

  // Sample every guest ten minutes into the shared arrival rush, before even
  // the least tolerant profile can abandon, then let the campaign play out.
  s.step(15 * 3600 + 10 * 60);
  LayoutOutcome outcome;
  int guests = 0;
  std::set<EntityId> launchReservationIds;
  // One leader per booking: couples and families share a single room.
  for (const auto &person : s.view().people)
    if (person.kind == PersonKind::Guest && person.partyIndex == 0) {
      launchReservationIds.insert(person.reservationId);
      ++guests;
    }
  require(guests == 6, "layout benchmark did not fill equivalent hotels");
  int latestLaunchDepartureDay = 0;
  for (const auto &reservation : s.view().reservations)
    if (launchReservationIds.contains(reservation.id))
      latestLaunchDepartureDay =
          std::max(latestLaunchDepartureDay, reservation.departureDay);
  require(latestLaunchDepartureDay > 0,
          "layout benchmark launch cohort has no dated departure");
  outcome.guestSatisfaction /= guests;

  // The $50 rate above is only a launch-cohort control so both layouts fill
  // identically. Restore the blueprint's normal $140 rate before measuring
  // steady-state economics; otherwise six rooms cannot cover the configured
  // reception/housekeeping payroll even at full occupancy.
  for (const auto &room : s.view().rooms)
    require(s.setRoomRate(room.id, 140).ok,
            "layout benchmark steady-state rate rejected");
  // Freeze new demand while the deliberately discounted launch cohort clears.
  // This gives reputation an equal six-guest causal sample instead of comparing
  // later populations whose size and composition already differ by layout.
  require(s.loadDefinitions(R"({"baseDemand":0})").ok,
          "layout benchmark launch flush demand rejected");
  const auto countWalked = [](const SimulationView &view) {
    int count = 0;
    for (const auto &reservation : view.reservations)
      count += reservation.walkedRelocated;
    return count;
  };
  // Flush through two full service days after the cohort's actual latest
  // departure. The target is derived from the six shared reservations, so both
  // layouts enter steady state on the same simulation day without a magic wait.
  const std::int64_t launchFlushTargetSecond =
      static_cast<std::int64_t>(latestLaunchDepartureDay + 2) * 86400;
  const auto beforeFlush = s.view();
  require(launchFlushTargetSecond > beforeFlush.elapsedSeconds,
          "layout benchmark launch flush target was not in the future");
  s.step(static_cast<double>(launchFlushTargetSecond -
                             beforeFlush.elapsedSeconds));
  const auto baseline = s.view();
  int completedLaunchReservations = 0;
  for (const auto &reservation : baseline.reservations)
    if (launchReservationIds.contains(reservation.id) && reservation.completed)
      ++completedLaunchReservations;
  require(completedLaunchReservations == 6,
          "layout benchmark launch cohort did not clear before measurement");
  outcome.launchCohortReputation = baseline.economy.reputation;
  // Use unsaturated steady demand so reputation/service quality can
  // materially affect conversion instead of being clamped to 100% demand.
  require(s.loadDefinitions(R"({"baseDemand":1.15})").ok,
          "layout benchmark steady demand rejected");
  s.step(20 * 86400);
  const auto final = s.view();
  const auto economy = final.economy;
  outcome.finalReputation = economy.reputation;
  outcome.completedStays =
      economy.completedStays - baseline.economy.completedStays;
  outcome.walkedRelocations = countWalked(final);
  int servedReservations = 0;
  for (const auto &reservation : final.reservations)
    if (launchReservationIds.contains(reservation.id)) {
      outcome.guestTravelSeconds += reservation.checkInTravelSeconds;
      outcome.guestWaitSeconds += reservation.checkInWaitSeconds;
      outcome.guestSatisfaction += reservation.satisfaction;
      ++servedReservations;
    }
  require(servedReservations == 6,
          "layout benchmark lost a launch reservation from history");
  outcome.guestSatisfaction /= servedReservations;
  outcome.revenueCents =
      economy.revenueCents - baseline.economy.revenueCents;
  outcome.payrollCents =
      economy.payrollCents - baseline.economy.payrollCents;
  outcome.supplyCostCents =
      economy.supplyCostCents - baseline.economy.supplyCostCents;
  outcome.utilityCostCents =
      economy.utilityCostCents - baseline.economy.utilityCostCents;
  outcome.operatingProfitCents =
      outcome.revenueCents - outcome.payrollCents - outcome.supplyCostCents -
      outcome.utilityCostCents;
  return outcome;
}

static void poor_layout_lowers_service_quality() {
  const auto efficient = run_layout_campaign(true);
  const auto poor = run_layout_campaign(false);
  std::cout << "Layout acceptance (efficient/poor): travel "
            << efficient.guestTravelSeconds << '/' << poor.guestTravelSeconds
            << " s, wait " << efficient.guestWaitSeconds << '/'
            << poor.guestWaitSeconds << " s, satisfaction "
            << efficient.guestSatisfaction << '/' << poor.guestSatisfaction
            << ", launch reputation " << efficient.launchCohortReputation << '/'
            << poor.launchCohortReputation << ", final reputation "
            << efficient.finalReputation << '/' << poor.finalReputation
            << ", stays " << efficient.completedStays << '/'
            << poor.completedStays << ", walks " << efficient.walkedRelocations
            << '/' << poor.walkedRelocations << ", revenue "
            << efficient.revenueCents << '/' << poor.revenueCents
            << ", payroll " << efficient.payrollCents << '/' << poor.payrollCents
            << ", supplies " << efficient.supplyCostCents << '/'
            << poor.supplyCostCents << ", utilities " << efficient.utilityCostCents
            << '/' << poor.utilityCostCents << ", operating profit "
            << efficient.operatingProfitCents << '/'
            << poor.operatingProfitCents << " cents\n";
  require(poor.guestTravelSeconds > efficient.guestTravelSeconds,
          "poor layout did not increase guest travel");
  require(poor.guestWaitSeconds > efficient.guestWaitSeconds,
          "poor layout did not increase completed check-in waits");
  require(poor.guestSatisfaction < efficient.guestSatisfaction,
          "poor layout did not lower guest satisfaction");
  require(poor.launchCohortReputation < efficient.launchCohortReputation,
          "poor layout did not lower equal-cohort hotel reputation");
  // Throughput is asserted deterministically by layout_has_consequences(),
  // where the near layout completes a fixed room turn before the far layout.
  // Completed-stay count remains diagnostic here because stay-length RNG makes
  // it unsuitable as a monotonic campaign throughput assertion.
  require(efficient.operatingProfitCents > 0,
          "efficient benchmark hotel was not operationally viable");
  // The fixed 20-day sample can contain different stay lengths and booking
  // counts. Revenue from one extra completed stay can outweigh the service
  // penalty, so profit is diagnostic rather than a monotonic layout oracle.
}

static void construction_preview_is_authoritative_and_read_only() {
  auto simulation = Simulation::tutorial(151);
  const auto before = simulation.save();

  const Position validTile{2, 30, 19};
  const auto tilePreview = simulation.previewBuildTile(validTile, TileKind::Floor);
  require(tilePreview.ok, "valid tile preview was rejected");
  require(simulation.save() == before, "valid tile preview mutated simulation state");
  auto tileExecution = simulation;
  require(tileExecution.buildTile(validTile, TileKind::Floor).ok,
          "tile preview accepted placement that execution rejected");

  const auto existingRoom = simulation.view().rooms.front();
  const Position invalidTile{
      existingRoom.floor, existingRoom.x + 1, existingRoom.y + 1};
  const auto invalidTilePreview =
      simulation.previewBuildTile(invalidTile, TileKind::Floor);
  auto invalidTileExecution = simulation;
  const auto invalidTileResult =
      invalidTileExecution.buildTile(invalidTile, TileKind::Floor);
  require(!invalidTilePreview.ok && !invalidTileResult.ok &&
              invalidTilePreview.message == invalidTileResult.message,
          "tile preview rejection diverged from authoritative construction");

  const RoomBlueprint validRoom{
      "Preview room", 2, 20, 12, 6, 6, {2, 22, 17}, 1, 1, 120};
  const auto roomPreview = simulation.previewBuildFurnishedRoom(validRoom);
  require(roomPreview.ok, "valid furnished-room preview was rejected");
  require(simulation.save() == before, "room preview mutated simulation state");
  auto roomExecution = simulation;
  require(roomExecution.buildFurnishedRoom(validRoom).ok,
          "room preview accepted placement that execution rejected");

  const RoomBlueprint overlapRoom{
      "Overlap", existingRoom.floor, existingRoom.x, existingRoom.y,
      existingRoom.width, existingRoom.height, existingRoom.door,
      existingRoom.beds, existingRoom.baths, 120};
  const auto overlapPreview =
      simulation.previewBuildFurnishedRoom(overlapRoom);
  auto overlapExecution = simulation;
  const auto overlapResult = overlapExecution.buildFurnishedRoom(overlapRoom);
  require(!overlapPreview.ok && !overlapResult.ok &&
              overlapPreview.message == overlapResult.message,
          "room preview rejection diverged from authoritative construction");
  require(simulation.save() == before,
          "construction previews changed authoritative state");
}

static void extreme_room_footprints_fail_closed_without_overflow() {
  auto simulation = Simulation::tutorial(152);
  const auto before = simulation.save();

  const RoomBlueprint hugePositive{
      "Huge positive", 0, INT_MAX - 2, INT_MAX - 2, INT_MAX, INT_MAX,
      {0, INT_MAX - 2, INT_MAX - 2}, 1, 1, 120};
  const auto positivePreview =
      simulation.previewBuildFurnishedRoom(hugePositive);
  require(!positivePreview.ok,
          "overflowing positive room footprint was accepted by preview");
  auto positiveExecution = simulation;
  const auto positiveResult =
      positiveExecution.buildFurnishedRoom(hugePositive);
  require(!positiveResult.ok &&
              positiveResult.message == positivePreview.message,
          "overflowing positive room footprint diverged between preview and execution");

  const RoomBlueprint hugeNegative{
      "Huge negative", 0, INT_MIN, INT_MIN, INT_MAX, INT_MAX,
      {0, INT_MIN, INT_MIN}, 1, 1, 120};
  const auto negativePreview =
      simulation.previewBuildFurnishedRoom(hugeNegative);
  require(!negativePreview.ok,
          "overflowing negative room footprint was accepted by preview");
  auto negativeExecution = simulation;
  const auto negativeResult =
      negativeExecution.buildFurnishedRoom(hugeNegative);
  require(!negativeResult.ok &&
              negativeResult.message == negativePreview.message,
          "overflowing negative room footprint diverged between preview and execution");

  require(simulation.save() == before,
          "extreme room footprint validation mutated authoritative state");
}

static void corrupt_room_spatial_state_is_rejected_on_load() {
  auto simulation = Simulation::tutorial(153);
  const auto view = simulation.view();
  require(view.rooms.size() >= 2,
          "room-spatial corruption test requires two rooms");

  {
    auto lines = splitSaveLines(simulation.save());
    const auto lineIndex = roomLine(lines, view.rooms.front());
    auto tokens = whitespaceTokens(lines[lineIndex]);
    require(tokens.size() == 19,
            "unexpected serialized room token count");
    tokens[17] = view.rooms.front().reachable ? "0" : "1";
    lines[lineIndex] = joinTokens(tokens);
    requireSimulationLoadRejected(
        joinSaveLines(lines),
        "save loader trusted a room reachability flag that disagreed with map topology");
  }

  {
    auto lines = splitSaveLines(simulation.save());
    const auto &first = view.rooms[0];
    const auto &second = view.rooms[1];
    const auto secondLine = roomLine(lines, second);
    auto tokens = whitespaceTokens(lines[secondLine]);
    require(tokens.size() == 19,
            "unexpected serialized overlap room token count");
    tokens[2] = std::to_string(first.door.floor);
    tokens[3] = std::to_string(first.door.x);
    tokens[4] = std::to_string(first.door.y);
    tokens[6] = std::to_string(first.floor);
    tokens[7] = std::to_string(first.x);
    tokens[8] = std::to_string(first.y);
    tokens[9] = std::to_string(first.width);
    tokens[10] = std::to_string(first.height);
    tokens[17] = first.reachable ? "1" : "0";
    lines[secondLine] = joinTokens(tokens);
    requireSimulationLoadRejected(
        joinSaveLines(lines),
        "save loader accepted overlapping room footprints");
  }
}

static void construction_preserves_property_invariants() {
  auto s = Simulation::tutorial(15);
  auto r = s.view().rooms.front();
  require(!s.buildTile({0, 0, 8}, TileKind::Floor),
          "entrance destruction accepted");
  require(!s.buildTile({r.floor, r.x + 1, r.y + 1}, TileKind::Floor),
          "room mutation accepted");
  require(!s.isReachable({0, -1, 0}, {0, -1, 0}),
          "same invalid position reachable");
  require(s.buildTile({0, 3, 8}, TileKind::Wall).ok, "corridor edit rejected");
  require(!room(s.view(), r.id).reachable, "room reachability not invalidated");
}

static void cached_routes_invalidate_after_topology_edits() {
  Simulation s(91, 16, 10, 1);
  for (int x = 0; x <= 11; ++x)
    require(
        s.buildTile({0, x, 3}, x == 0 ? TileKind::Entrance : TileKind::Floor)
            .ok,
        "route-cache corridor build failed");
  require(s.buildTile({0, 2, 3}, TileKind::SupplyCloset).ok,
          "route-cache closet build failed");
  const auto built =
      s.buildFurnishedRoom({"101", 0, 10, 4, 3, 3, {0, 10, 4}, 1, 1, 120});
  require(built.ok, "route-cache room build failed");
  const auto cleaner =
      s.hireStaff({"Cleaner", PersonKind::Housekeeper, 0, 0, 18});
  require(cleaner.ok, "route-cache cleaner hire failed");
  require(s.loadDefinitions(R"({"baseDemand":0})").ok,
          "route-cache definitions rejected");
  require(s.requestClean(built.id).ok,
          "route-cache cleaning request failed");

  s.step(3);
  auto beforeEdit = s.view();
  const auto cleanerBefore =
      std::find_if(beforeEdit.people.begin(), beforeEdit.people.end(),
                   [&](const auto &person) { return person.id == cleaner.id; });
  require(cleanerBefore != beforeEdit.people.end() &&
              cleanerBefore->position.x == 3,
          "route-cache test did not establish an active cached route");

  require(s.buildTile({0, 5, 3}, TileKind::Wall).ok,
          "route-cache topology edit was rejected");
  require(!s.isReachable({0, 3, 3}, {0, 10, 4}),
          "route-cache topology edit did not sever the corridor");

  s.step(5);
  const auto afterEdit = s.view();
  const auto cleanerAfter =
      std::find_if(afterEdit.people.begin(), afterEdit.people.end(),
                   [&](const auto &person) { return person.id == cleaner.id; });
  require(cleanerAfter != afterEdit.people.end() &&
              cleanerAfter->position.x == 3,
          "traveler followed a stale cached route through a new wall");
}

static void invalid_inputs_are_rejected() {
  auto s = Simulation::tutorial(16);
  auto cash = s.view().economy.cashCents;
  require(!s.setRoomRate(s.view().rooms.front().id, NAN),
          "NaN room rate accepted");
  require(!s.orderSupplies({INT_MAX, INT_MAX, INT_MAX, INT_MAX, INT_MAX}),
          "overflowing supply order accepted");
  require(s.view().economy.cashCents == cash, "invalid order changed cash");
  require(!s.loadDefinitions(R"({"baseDemand": 1 garbage})"),
          "malformed JSON accepted");
  require(!s.loadDefinitions(R"({"utilityPerRoomDayCents":1.5})"),
          "fractional smallest-currency utility cost accepted");
  auto saved = s.save();
  auto pos = saved.find("HHGS 14 16 32 20 3");
  require(pos == 0, "unexpected save header");
  saved.replace(std::string("HHGS 14 16 ").size(), 2, "99");
  bool rejected = false;
  try {
    (void)Simulation::load(saved);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, "invalid saved dimensions accepted");
  saved = s.save();
  size_t line = 0;
  for (int n = 0; n < 5; ++n)
    line = saved.find('\n', line) + 1;
  auto lineEnd = saved.find('\n', line);
  saved.replace(line, lineEnd - line, "9999999");
  rejected = false;
  try {
    (void)Simulation::load(saved);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, "giant saved room count accepted");

  rejected = false;
  try {
    (void)Simulation::load(s.save() + "TRAILING GARBAGE");
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, "trailing save data accepted");

  saved = s.save();
  const auto firstRoom = s.view().rooms[0];
  const auto secondRoom = s.view().rooms[1];
  const std::string secondRoomRecord =
      std::to_string(secondRoom.id) + " \"" + secondRoom.name + "\"";
  pos = saved.find(secondRoomRecord);
  require(pos != std::string::npos, "second room save record missing");
  saved.replace(pos, std::to_string(secondRoom.id).size(),
                std::to_string(firstRoom.id));
  rejected = false;
  try {
    (void)Simulation::load(saved);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, "duplicate global entity ID accepted");

  auto booked = Simulation::tutorial(160);
  require(booked.loadDefinitions(R"({"baseDemand":100})").ok,
          "corrupt-reference test definitions rejected");
  booked.step(3600);
  saved = booked.save();
  const auto reservation = booked.view().reservations.front();
  const std::string reservationRecord = std::to_string(reservation.id) + " \"" +
                                        reservation.guestName + "\" " +
                                        std::to_string(reservation.roomId);
  pos = saved.find(reservationRecord);
  require(pos != std::string::npos, "reservation save record missing");
  pos += reservationRecord.size() - std::to_string(reservation.roomId).size();
  saved.replace(pos, std::to_string(reservation.roomId).size(), "999999");
  rejected = false;
  try {
    (void)Simulation::load(saved);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, "reservation reference to missing room accepted");
}

static void corrupt_task_progress_is_rejected_on_load() {
  auto simulation = Simulation::tutorial(161);
  const auto roomId = simulation.view().rooms.front().id;
  require(simulation.requestClean(roomId).ok,
          "task-progress test could not create turnover work");

  const auto view = simulation.view();
  const auto taskIt =
      std::find_if(view.tasks.begin(), view.tasks.end(), [](const auto &task) {
        return task.kind == TaskKind::Turnover &&
               task.status != TaskStatus::Completed;
      });
  require(taskIt != view.tasks.end(),
          "task-progress test did not expose active turnover work");

  std::ostringstream originalRecord;
  originalRecord << taskIt->id << ' ' << static_cast<int>(taskIt->kind) << ' '
                 << static_cast<int>(taskIt->status) << ' ' << taskIt->targetId
                 << ' ' << taskIt->employeeId << ' ' << taskIt->target.floor
                 << ' ' << taskIt->target.x << ' ' << taskIt->target.y << ' '
                 << taskIt->workRemainingSeconds << " \"\" "
                 << taskIt->workRemainingSeconds << " 0";

  const std::string original = originalRecord.str();
  auto corrupt = simulation.save();
  auto recordPosition = corrupt.find(original);
  require(recordPosition != std::string::npos,
          "task-progress test could not locate serialized turnover record");

  std::ostringstream zeroRemainingRecord;
  zeroRemainingRecord << taskIt->id << ' ' << static_cast<int>(taskIt->kind)
                      << ' ' << static_cast<int>(taskIt->status) << ' '
                      << taskIt->targetId << ' ' << taskIt->employeeId << ' '
                      << taskIt->target.floor << ' ' << taskIt->target.x << ' '
                      << taskIt->target.y << " 0 \"\" "
                      << taskIt->workRemainingSeconds << " 0";
  corrupt.replace(recordPosition, original.size(), zeroRemainingRecord.str());

  bool rejected = false;
  try {
    (void)Simulation::load(corrupt);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, "active task with zero work remaining was accepted");

  corrupt = simulation.save();
  recordPosition = corrupt.find(original);
  require(recordPosition != std::string::npos,
          "task-progress test lost serialized turnover record");

  std::ostringstream excessiveRemainingRecord;
  excessiveRemainingRecord
      << taskIt->id << ' ' << static_cast<int>(taskIt->kind) << ' '
      << static_cast<int>(taskIt->status) << ' ' << taskIt->targetId << ' '
      << taskIt->employeeId << ' ' << taskIt->target.floor << ' '
      << taskIt->target.x << ' ' << taskIt->target.y << ' '
      << taskIt->workRemainingSeconds + 1 << " \"\" "
      << taskIt->workRemainingSeconds << " 0";
  corrupt.replace(recordPosition, original.size(),
                  excessiveRemainingRecord.str());

  rejected = false;
  try {
    (void)Simulation::load(corrupt);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  require(rejected, "task progress greater than declared total was accepted");
}

static void completed_tasks_do_not_replay_when_staff_are_fired() {
  auto s = Simulation::tutorial(21);
  auto roomId = s.view().rooms.front().id;
  require(s.requestClean(roomId).ok, "clean request rejected");
  s.step(5 * 3600);
  auto before = s.view();
  EntityId cleaner = 0;
  EntityId completedTask = 0;
  for (const auto &task : before.tasks)
    if (task.kind == TaskKind::Turnover &&
        task.status == TaskStatus::Completed) {
      cleaner = task.employeeId;
      completedTask = task.id;
    }
  require(cleaner && completedTask, "turnover did not complete");
  require(s.fireStaff(cleaner).ok, "cleaner dismissal rejected");
  for (const auto &task : s.view().tasks)
    if (task.id == completedTask)
      require(task.status == TaskStatus::Completed,
              "completed task replayed after dismissal");
}

static void occupied_rooms_cannot_enter_repair_turnover() {
  auto s = Simulation::tutorial(22);
  require(s.loadDefinitions(R"({"baseDemand":100})").ok,
          "occupied-room test definitions rejected");
  s.step(5000);
  EntityId occupied = 0;
  for (const auto &r : s.view().rooms)
    if (r.status == RoomStatus::Occupied)
      occupied = r.id;
  require(occupied, "tutorial guest did not check in");
  require(!s.requestRepair(occupied), "occupied room accepted repair request");
}

static void carried_turnover_supplies_survive_shift_change() {
  Simulation s(23, 16, 10, 1);
  for (int x = 0; x < 12; ++x)
    require(
        s.buildTile({0, x, 3}, x == 0 ? TileKind::Entrance : TileKind::Floor)
            .ok,
        "corridor build failed");
  require(s.buildTile({0, 2, 3}, TileKind::SupplyCloset).ok, "closet failed");
  auto r = s.buildFurnishedRoom({"101", 0, 4, 4, 5, 5, {0, 4, 4}, 1, 1, 100});
  require(r.ok, "room build failed");
  require(
      s.loadDefinitions(
           R"({"baseDemand":0,"turnoverWorkSeconds":4000,"initialLinen":1,"initialTowels":2,"initialAmenities":1,"initialChemicals":1})")
          .ok,
      "definitions failed");
  require(s.hireStaff({"Cleaner", PersonKind::Housekeeper, 0, 1, 18}).ok,
          "cleaner hire failed");
  require(s.requestClean(r.id).ok, "clean request failed");
  s.step(25 * 3600);
  require(room(s.view(), r.id).status == RoomStatus::VacantReady,
          "carried supplies blocked resumed turnover");
}

static void tutorial_campaign_can_operate_profitably() {
  auto s = Simulation::tutorial(24);
  const auto openingCash = s.view().economy.cashCents;
  for (int day = 0; day < 30; ++day) {
    const auto view = s.view();
    auto projected = view.inventory;
    for (const auto &pending : view.supplyOrders) {
      if (pending.delivered)
        continue;
      projected.linen += pending.items.linen;
      projected.towels += pending.items.towels;
      projected.amenities += pending.items.amenities;
      projected.chemicals += pending.items.chemicals;
      projected.parts += pending.items.parts;
    }
    const SupplyOrder replenish{
        projected.linen < 12 ? 30 : 0,
        projected.towels < 24 ? 60 : 0,
        projected.amenities < 12 ? 30 : 0,
        projected.chemicals < 12 ? 30 : 0,
        projected.parts < 2 ? 5 : 0};
    if (replenish.linen || replenish.towels || replenish.amenities ||
        replenish.chemicals || replenish.parts) {
      const auto order = s.orderSupplies(replenish);
      require(order.ok, "viable tutorial could not fund routine supplies");
    }
    s.step(86400);
  }
  const auto economy = s.view().economy;
  const auto operatingProfit = economy.revenueCents - economy.payrollCents -
                               economy.supplyCostCents -
                               economy.utilityCostCents;
  require(economy.completedStays >= 30,
          "tutorial did not sustain meaningful guest throughput");
  require(operatingProfit > 0, "fully occupied tutorial loses money by design");
  require(economy.cashCents > openingCash && !economy.distressed,
          "successful tutorial cannot finance expansion");
}

static void guest_needs_follow_the_satisfied_score_convention() {
  auto s = Simulation::tutorial(25);
  require(s.view().hour == 14, "tutorial does not open before arrival peak");
  require(s.loadDefinitions(R"({"baseDemand":100})").ok,
          "high-demand test definitions rejected");
  s.step(3600);
  const auto arrived = s.view();
  const PersonView *guest = nullptr;
  for (const auto &person : arrived.people)
    if (person.kind == PersonKind::Guest) {
      guest = &person;
      break;
    }
  require(guest, "no guest arrived during the 15:00 arrival window");
  require(guest->hunger > 80 && guest->rest > 80,
          "guest needs did not begin mostly satisfied");
  const auto hungerBefore = guest->hunger;
  const auto restBefore = guest->rest;
  s.step(60);
  for (const auto &person : s.view().people)
    if (person.id == guest->id) {
      require(person.hunger < hungerBefore,
              "hunger satisfaction increased while awake");
      require(person.rest < restBefore, "energy did not decay while awake");
      return;
    }
  require(false, "arrived guest disappeared");
}

static void guest_need_loss_definitions_reject_negative_values() {
  auto s = Simulation::tutorial(251);
  require(!s.loadDefinitions(R"({"guestHungerPerMinute":-1})"),
          "negative hunger loss was accepted");
  require(!s.loadDefinitions(R"({"guestRestLossPerMinute":-1})"),
          "negative rest loss was accepted");
  require(s.loadDefinitions(
                 R"({"guestHungerPerMinute":0,"guestRestLossPerMinute":0})")
              .ok,
          "zero guest need losses were rejected");
}

static void checked_in_guests_follow_a_day_night_room_cycle() {
  auto s = Simulation::tutorial(250);
  require(s.loadDefinitions(R"({"baseDemand":100})").ok,
          "guest cycle test definitions rejected");
  s.step(2 * 3600);
  bool awakeInRoom = false;
  for (const auto &person : s.view().people)
    awakeInRoom |=
        person.kind == PersonKind::Guest && person.state == PersonState::Idle;
  require(awakeInRoom, "checked-in daytime guest remained asleep");

  s.step(6 * 3600);
  bool sleeping = false;
  for (const auto &person : s.view().people)
    sleeping |= person.kind == PersonKind::Guest &&
                person.state == PersonState::Sleeping;
  require(sleeping, "in-room guest did not sleep at 22:00");

  s.step(9 * 3600);
  bool awakeNextMorning = false;
  for (const auto &person : s.view().people)
    awakeNextMorning |=
        person.kind == PersonKind::Guest && person.state == PersonState::Idle;
  require(awakeNextMorning, "in-room guest did not wake at 07:00");
}

static void room_price_changes_booking_demand() {
  auto fair = Simulation::tutorial(26);
  auto overpriced = Simulation::tutorial(26);
  require(fair.loadDefinitions(R"({"baseDemand":100})").ok &&
              overpriced.loadDefinitions(R"({"baseDemand":100})").ok,
          "price-demand test definitions rejected");
  for (const auto &roomView : overpriced.view().rooms)
    require(overpriced.setRoomRate(roomView.id, 500).ok,
            "price-demand test could not set room rate");
  fair.step(2 * 86400);
  overpriced.step(2 * 86400);
  require(!fair.view().reservations.empty(),
          "fair rates did not attract high-demand bookings");
  require(overpriced.view().reservations.empty(),
          "rates above the market budget still attracted bookings");
}

static void checkout_requires_physical_reception_service() {
  auto s = Simulation::tutorial(27);
  require(s.loadDefinitions(R"({"baseDemand":100})").ok,
          "checkout test definitions rejected");
  s.step(2 * 3600);
  EntityId receptionist = 0;
  for (const auto &person : s.view().people)
    if (person.kind == PersonKind::Receptionist)
      receptionist = person.id;
  require(receptionist, "checkout test receptionist missing");
  require(s.fireStaff(receptionist).ok,
          "checkout test could not dismiss receptionist");
  s.step(4 * 86400);
  auto withoutService = s.view();
  require(withoutService.economy.completedStays == 0 &&
              withoutService.reviews.empty(),
          "stay completed without physical checkout service");
  bool checkoutWaiting = false;
  for (const auto &task : withoutService.tasks)
    checkoutWaiting |=
        task.kind == TaskKind::CheckOut && task.status != TaskStatus::Completed;
  require(checkoutWaiting,
          "missing checkout task while reception was unmanned");

  require(s.hireStaff({"Relief", PersonKind::Receptionist, 0, 0, 20}).ok,
          "checkout test relief receptionist hire failed");
  s.step(2 * 3600);
  const auto recovered = s.view();
  require(recovered.economy.completedStays > 0 && !recovered.reviews.empty() &&
              recovered.economy.revenueCents > 0,
          "checkout service did not finalize stays and revenue");
  const auto liveView = s.view(false);
  require(std::all_of(liveView.reservations.begin(), liveView.reservations.end(),
                      [](const auto &reservation) {
                        return !reservation.completed;
                      }),
          "client view retained completed reservation history");
  require(s.view().reservations.size() > liveView.reservations.size(),
          "full SimulationView no longer retained completed reservations");
}

static void room_commands_preserve_reservations_and_repair_state() {
  auto reserved = Simulation::tutorial(28);
  require(reserved.loadDefinitions(R"({"baseDemand":100})").ok,
          "room lifecycle test definitions rejected");
  reserved.step(3600);
  EntityId reservedRoom = 0;
  for (const auto &roomView : reserved.view().rooms)
    if (roomView.reservationId)
      reservedRoom = roomView.id;
  require(reservedRoom, "room lifecycle test made no reservation");
  require(!reserved.requestClean(reservedRoom),
          "reserved room accepted a cleaning request");
  require(!reserved.closeRoom(reservedRoom, true),
          "reserved room accepted a closure request");

  auto repair = Simulation::tutorial(29);
  const auto roomId = repair.view().rooms.front().id;
  require(repair.requestRepair(roomId).ok,
          "room lifecycle test could not request repair");
  require(!repair.closeRoom(roomId, false),
          "active repair was bypassed by reopening the room");

  auto closed = Simulation::tutorial(30);
  const auto closableId = closed.view().rooms.front().id;
  require(closed.closeRoom(closableId, true).ok,
          "vacant room could not be closed");
  require(room(closed.view(), closableId).closed,
          "player closure is not visible in the simulation view");
  require(closed.closeRoom(closableId, false).ok &&
              !room(closed.view(), closableId).closed,
          "healthy player-closed room could not reopen");

  auto servicing = Simulation::tutorial(31);
  const auto servicedId = servicing.view().rooms.front().id;
  require(servicing.requestClean(servicedId).ok,
          "room lifecycle test could not request cleaning");
  require(!servicing.requestRepair(servicedId),
          "room accepted overlapping cleaning and repair work");
  require(!servicing.removeRoom(servicedId),
          "room with active service work was demolished");
}

static void queued_turnover_survives_room_closure_and_save_load() {
  auto s = Simulation::tutorial(38);
  const auto roomId = s.view().rooms.front().id;
  require(s.requestClean(roomId).ok,
          "closure regression cleaning request failed");
  require(s.closeRoom(roomId, true).ok,
          "closure regression room could not be closed");

  s.step(1);
  auto loaded = Simulation::load(s.save());
  const auto closedView = loaded.view();
  require(room(closedView, roomId).closed &&
              room(closedView, roomId).status == RoomStatus::OutOfOrder,
          "closed room left the unavailable lifecycle state");

  bool queued = false;
  for (const auto &task : closedView.tasks)
    if (task.kind == TaskKind::Turnover && task.targetId == roomId &&
        task.status != TaskStatus::Completed) {
      queued = true;
      require(task.status == TaskStatus::Blocked && task.employeeId == 0,
              "closed-room turnover was not suspended in the queue");
    }
  require(queued, "closed-room turnover disappeared from its lifecycle");
  require(loaded.save() == s.save(),
          "closed-room turnover did not round-trip exactly");

  require(s.closeRoom(roomId, false).ok &&
              loaded.closeRoom(roomId, false).ok,
          "closed-room turnover scenario could not reopen the room");
  s.step(3600);
  loaded.step(3600);
  require(s.save() == loaded.save(),
          "closed-room turnover diverged after deterministic continuation");
  require(room(loaded.view(), roomId).status == RoomStatus::VacantReady,
          "reopened room did not complete its queued turnover");
}

static void out_of_order_rooms_do_not_dilute_available_capacity() {
  auto s = Simulation::tutorial(39);
  EntityId maintenanceId = 0;
  for (const auto &person : s.view().people)
    if (person.kind == PersonKind::Maintenance)
      maintenanceId = person.id;
  require(maintenanceId != 0 && s.fireStaff(maintenanceId).ok,
          "occupancy regression could not remove maintenance coverage");

  const auto unavailableRoomId = s.view().rooms.front().id;
  require(s.requestRepair(unavailableRoomId).ok,
          "occupancy regression could not make a room unavailable");
  require(s.loadDefinitions(
                 R"({"baseDemand":100,"checkInWorkSeconds":1})")
              .ok,
          "occupancy regression definitions rejected");
  s.step(2 * 3600);

  const auto view = s.view();
  int occupied = 0;
  int outOfOrder = 0;
  for (const auto &roomView : view.rooms) {
    occupied += roomView.status == RoomStatus::Occupied;
    outOfOrder += roomView.status == RoomStatus::OutOfOrder;
  }
  require(outOfOrder == 1, "occupancy regression lost its unavailable room");
  require(occupied == static_cast<int>(view.rooms.size()) - outOfOrder,
          "occupancy regression did not fill every available room");
  require(std::abs(view.economy.occupancy - 1.0) < 1e-12,
          "out-of-order room diluted available occupancy capacity");
}

static void worn_rooms_create_physical_maintenance_work() {
  auto s = Simulation::tutorial(32);
  require(
      s.loadDefinitions(R"({"baseDemand":0,"roomConditionLossPerDay":100})").ok,
      "maintenance wear definitions rejected");
  const auto partsBefore = s.view().inventory.parts;
  s.step(24 * 3600);
  auto failed = s.view();
  int failedRooms = 0;
  int repairs = 0;
  for (const auto &roomView : failed.rooms)
    failedRooms += roomView.status == RoomStatus::OutOfOrder;
  for (const auto &task : failed.tasks)
    repairs +=
        task.kind == TaskKind::Repair && task.status != TaskStatus::Completed;
  require(failedRooms > 0 && repairs == failedRooms,
          "engineering wear did not create one repair task per failed room");
  require(s.loadDefinitions(R"({"roomConditionLossPerDay":0})").ok,
          "maintenance stabilization definitions rejected");

  s.step(22 * 3600);
  auto serviced = s.view();
  bool restored = false;
  for (const auto &roomView : serviced.rooms)
    restored |=
        roomView.condition >= 80 && roomView.status != RoomStatus::OutOfOrder;
  require(restored, "maintenance staff did not restore a failed room");
  require(serviced.inventory.parts < partsBefore,
          "repair completed without consuming a spare part");
}

static void payroll_uses_exact_integer_currency_units() {
  Simulation s(33, 8, 8, 1);
  require(s.buildTile({0, 0, 0}, TileKind::Entrance).ok,
          "payroll test entrance build failed");
  require(s.hireStaff({"Exact", PersonKind::Receptionist, 0, 0, 19.99}).ok,
          "payroll test employee hire failed");
  require(s.view().people.front().hourlyWageCents == 1999,
          "hourly wage was not stored in smallest currency units");
  s.step(86400);
  require(s.view().economy.payrollCents == 1999 * 24,
          "fractional-cent wage accrual drifted over one day");
}

static void fatigue_tracks_work_instead_of_idle_shift_time() {
  Simulation s(34, 12, 10, 1);
  for (int x = 0; x < 8; ++x)
    require(
        s.buildTile({0, x, 0}, x == 0 ? TileKind::Entrance : TileKind::Floor)
            .ok,
        "fatigue test corridor build failed");
  require(s.buildTile({0, 2, 0}, TileKind::SupplyCloset).ok,
          "fatigue test closet build failed");
  const auto built =
      s.buildFurnishedRoom({"101", 0, 4, 1, 3, 3, {0, 4, 1}, 1, 1, 100});
  require(built.ok, "fatigue test room build failed");
  const auto hired = s.hireStaff({"Worker", PersonKind::Housekeeper, 0, 8, 18});
  require(hired.ok, "fatigue test employee hire failed");
  s.step(4 * 3600);
  double idleFatigue = -1;
  for (const auto &person : s.view().people)
    if (person.id == hired.id)
      idleFatigue = person.fatigue;
  require(idleFatigue == 0, "idle shift time created employee fatigue");

  require(s.requestClean(built.id).ok, "fatigue test clean request failed");
  s.step(2100);
  double workFatigue = 0;
  for (const auto &person : s.view().people)
    if (person.id == hired.id)
      workFatigue = person.fatigue;
  require(workFatigue > 0, "heavy room work created no fatigue");
  s.step(8 * 3600);
  double recoveredFatigue = -1;
  for (const auto &person : s.view().people)
    if (person.id == hired.id)
      recoveredFatigue = person.fatigue;
  require(recoveredFatigue == 0, "off-duty recovery did not clear fatigue");
}

static void long_campaign_bounds_transient_history() {
  auto s = Simulation::tutorial(37);
  require(
      s.loadDefinitions(
           R"({"baseDemand":100,"turnoverWorkSeconds":1,"checkInWorkSeconds":1,"roomConditionLossPerDay":0,"initialLinen":400,"initialTowels":500,"initialAmenities":200,"initialChemicals":200})")
          .ok,
      "long-campaign definitions rejected");
  constexpr int targetCompletedStays = 40;
  constexpr int maxCampaignDays = 40;
  for (int campaignDay = 0;
       campaignDay < maxCampaignDays &&
       s.view().economy.completedStays < targetCompletedStays;
       ++campaignDay)
    s.step(86400);

  const auto view = s.view();
  if (view.economy.completedStays < targetCompletedStays)
    throw std::runtime_error(
        "long campaign did not exercise enough guest turnover: completed " +
        std::to_string(view.economy.completedStays) + " stays after " +
        std::to_string(maxCampaignDays) + " days");
  require(view.tasks.size() <= 128 + view.rooms.size() * 3,
          "completed task history grew without a bound");
  require(view.people.size() <= view.rooms.size() + 3,
          "departed guest actors accumulated in the live world");

  const auto reloaded = Simulation::load(s.save()).view();
  require(reloaded.tasks.size() == view.tasks.size() &&
              reloaded.people.size() == view.people.size() &&
              reloaded.economy.completedStays == view.economy.completedStays,
          "bounded campaign state did not round-trip through the save");
}

static void hhgs12_migrates_to_current_checkin_state() {
  auto source = Simulation::tutorial(89);
  const auto sourceView = source.view();
  auto legacy = source.save();
  require(legacy.rfind("HHGS 14 ", 0) == 0,
          "migration fixture was not emitted as HHGS 14");
  const auto checkInSection = legacy.find("RESERVATION_CHECKIN_STATE ");
  require(checkInSection != std::string::npos,
          "save omitted reservation check-in state");
  legacy.erase(checkInSection);
  legacy.replace(0, std::string("HHGS 14 ").size(), "HHGS 12 ");

  auto migrated = Simulation::load(legacy);
  const auto migratedView = migrated.view();
  require(migrated.save().rfind("HHGS 14 ", 0) == 0,
          "HHGS 12 save did not migrate to HHGS 14");
  require(migratedView.rooms.size() == sourceView.rooms.size() &&
              migratedView.people.size() == sourceView.people.size() &&
              migratedView.economy.cashCents == sourceView.economy.cashCents,
          "HHGS 12 migration changed authoritative base simulation state");
}

static void excessive_checkin_delays_release_walked_guests() {
  auto s = Simulation::tutorial(90);
  require(s.loadDefinitions(R"({"baseDemand":100})").ok,
          "walked-guest definitions rejected");
  EntityId receptionist = 0;
  for (const auto &person : s.view().people)
    if (person.kind == PersonKind::Receptionist)
      receptionist = person.id;
  require(receptionist && s.fireStaff(receptionist).ok,
          "walked-guest fixture could not remove reception coverage");
  s.step(95 * 60);
  const auto view = s.view();
  int walked = 0;
  std::int64_t checkInTravel = 0;
  int checkInWait = 0;
  for (const auto &reservation : view.reservations) {
    walked += reservation.walkedRelocated;
    checkInTravel += reservation.checkInTravelSeconds;
    checkInWait += reservation.checkInWaitSeconds;
  }
  require(walked > 0 && view.economy.completedStays == 0,
          "unserved check-in queue produced no walked guests");
  for (const auto &room : view.rooms)
    require(room.reservationId == 0 && room.status == RoomStatus::VacantReady,
            "walked guest left a room unavailable for resale");
  for (const auto &task : view.tasks)
    require(task.kind != TaskKind::CheckIn ||
                task.status == TaskStatus::Completed,
            "walked guest left an active check-in task");
  const auto saved = s.save();
  const auto restored = Simulation::load(saved).view();
  int restoredWalked = 0;
  std::int64_t restoredCheckInTravel = 0;
  int restoredCheckInWait = 0;
  for (const auto &reservation : restored.reservations) {
    restoredWalked += reservation.walkedRelocated;
    restoredCheckInTravel += reservation.checkInTravelSeconds;
    restoredCheckInWait += reservation.checkInWaitSeconds;
  }
  require(restoredWalked == walked &&
              restoredCheckInTravel == checkInTravel &&
              restoredCheckInWait == checkInWait &&
              Simulation::load(saved).save() == saved,
          "walked reservation did not round-trip exactly");
}

int main() {
  try {
    oversized_time_advance_is_rejected_before_iteration();
    map_dimensions_must_fit_internal_index_space();
    long_campaign_bounds_transient_history();
    payroll_uses_exact_integer_currency_units();
    fatigue_tracks_work_instead_of_idle_shift_time();
    construction_and_routes();
    repeated_navigation_queries_preserve_topology();
    indexed_actor_mutations_preserve_deterministic_state();
    tutorial_contains_explicit_lobby_space();
    construction_is_atomic_and_budget_limited();
    operational_infrastructure_cannot_strand_service();
    checked_in_guests_follow_a_day_night_room_cycle();
    turnover_resources_and_accounts();
    deterministic_save_continuation();
    layout_has_consequences();
    hhgs12_migrates_to_current_checkin_state();
    excessive_checkin_delays_release_walked_guests();
    poor_layout_lowers_service_quality();
    construction_preview_is_authoritative_and_read_only();
    extreme_room_footprints_fail_closed_without_overflow();
    corrupt_room_spatial_state_is_rejected_on_load();
    construction_preserves_property_invariants();
    cached_routes_invalidate_after_topology_edits();
    invalid_inputs_are_rejected();
    corrupt_task_progress_is_rejected_on_load();
    completed_tasks_do_not_replay_when_staff_are_fired();
    occupied_rooms_cannot_enter_repair_turnover();
    carried_turnover_supplies_survive_shift_change();
    tutorial_campaign_can_operate_profitably();
    guest_needs_follow_the_satisfied_score_convention();
    room_price_changes_booking_demand();
    checkout_requires_physical_reception_service();
    room_commands_preserve_reservations_and_repair_state();
    worn_rooms_create_physical_maintenance_work();
  } catch (const std::exception &e) {
    std::cerr << "FAIL: " << e.what() << '\n';
    return 1;
  }
  std::cout << "All simulation behavior tests passed\n";
}
