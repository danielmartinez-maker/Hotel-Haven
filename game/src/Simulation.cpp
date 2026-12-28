#include "hh/game/Simulation.h"
#include "hh/game/BuildJobs.h"
#include "hh/game/BuildingSystems.h"
#include "hh/game/Construction.h"
#include "hh/game/GuestGoals.h"
#include "hh/game/GuestPsychology.h"
#include "hh/game/GuestPsychologyArchive.h"
#include "hh/game/GuestRecovery.h"
#include "hh/game/GuestReviews.h"
#include "hh/game/GuestStay.h"
#include "hh/game/RoomTopology.h"
#include "hh/assets/Json.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <iomanip>
#include <limits>
#include <optional>
#include <queue>
#include <random>
#include <sstream>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>

namespace hh::game {
namespace {
constexpr int MaxMapWidth = 512;
constexpr int MaxMapHeight = 512;
constexpr int MaxMapFloors = 64;
constexpr double MaxSingleSimulationStepSeconds = 31.0 * 86400.0;

bool same(Position a, Position b) {
  return a.floor == b.floor && a.x == b.x && a.y == b.y;
}
int manhattan(Position a, Position b) {
  return std::abs(a.x - b.x) + std::abs(a.y - b.y) +
         std::abs(a.floor - b.floor) * 8;
}
template <class E> int ei(E e) { return static_cast<int>(e); }

int simulationDay(std::int64_t elapsedSeconds, int offset = 0) noexcept {
  constexpr std::int64_t secondsPerDay = 86400;
  const auto elapsedDays =
      std::max<std::int64_t>(0, elapsedSeconds) / secondsPerDay;
  const auto withOffset = elapsedDays + static_cast<std::int64_t>(offset);
  return static_cast<int>(std::clamp<std::int64_t>(
      withOffset, 0, std::numeric_limits<int>::max()));
}
StaffRole staffRole(PersonKind kind) {
  switch (kind) {
  case PersonKind::Receptionist:
    return StaffRole::Receptionist;
  case PersonKind::Maintenance:
    return StaffRole::Maintenance;
  case PersonKind::Housekeeper:
  case PersonKind::Guest:
    return StaffRole::Housekeeper;
  }
  return StaffRole::Housekeeper;
}
PersonKind personKind(StaffRole role) {
  switch (role) {
  case StaffRole::Receptionist:
    return PersonKind::Receptionist;
  case StaffRole::Maintenance:
    return PersonKind::Maintenance;
  case StaffRole::Housekeeper:
    return PersonKind::Housekeeper;
  }
  return PersonKind::Housekeeper;
}
using detail::passableKind;

[[nodiscard]] std::optional<std::size_t>
checkedTileCount(int width, int height, int floors) noexcept {
  if (width <= 0 || height <= 0 || floors <= 0)
    return std::nullopt;

  constexpr auto MaxIndexableTiles =
      static_cast<std::size_t>(std::numeric_limits<int>::max());
  std::size_t count = static_cast<std::size_t>(width);
  const auto heightSize = static_cast<std::size_t>(height);
  const auto floorSize = static_cast<std::size_t>(floors);
  if (heightSize > MaxIndexableTiles / count)
    return std::nullopt;
  count *= heightSize;
  if (floorSize > MaxIndexableTiles / count)
    return std::nullopt;
  count *= floorSize;
  return count;
}
struct Room : RoomView {};
struct Person : PersonView {
  EntityId reservation{};
  EntityId task{};
  std::int64_t accruedWageUnits{};
  std::int64_t shiftWorkedSeconds{};
  std::int64_t shiftInstanceKey{std::numeric_limits<std::int64_t>::min()};
  bool breakTaskCreated{};
};
struct Reservation : ReservationView {
  double checkoutCleanliness{100};
  bool arrived{};
  // Night (by the day it began) of the last recorded noise disturbance.
  int lastNoiseNight{-1};
};
struct Task : TaskView {
  double total{};
  bool resourcesClaimed{};
  double trainingSkillGain{};
};
struct PendingOrder : SupplyOrderView {};
constexpr std::int64_t freeDrinkCostCents = 500;
constexpr double normalReviewReputationWeight = .15;
constexpr double criticReviewReputationWeight =
    normalReviewReputationWeight * 5.0;
static_assert(criticReviewReputationWeight == .75);

std::uint64_t mixedSeed(std::uint64_t seed, std::uint64_t a,
                        std::uint64_t b, std::uint64_t c,
                        std::uint64_t stream = 0) {
  auto mix = [](std::uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
  };
  return mix(seed ^ mix(a) ^ mix(b + 0x632be59bd9b4e019ULL) ^
             mix(c + 0x8cb92baa7f3d8dd7ULL) ^ mix(stream));
}

GuestProfileView
generateGuestProfile(std::mt19937_64 &random,
                     const GuestArchetypeContext &context) {
  return detail::generateGuestProfileFromRandom(random, context);
}

bool validGuestProfile(const GuestProfileView &profile) {
  return detail::validGuestProfile(profile);
}

bool sameGuestProfile(const GuestProfileView &a, const GuestProfileView &b) {
  return a.archetype == b.archetype &&
         a.budgetPerNightCents == b.budgetPerNightCents &&
         a.priceSensitivity == b.priceSensitivity &&
         a.serviceSensitivity == b.serviceSensitivity &&
         a.cleanlinessSensitivity == b.cleanlinessSensitivity &&
         a.noiseSensitivity == b.noiseSensitivity &&
         a.privacySensitivity == b.privacySensitivity &&
         a.safetySensitivity == b.safetySensitivity &&
         a.comfortSensitivity == b.comfortSensitivity &&
         a.foodSensitivity == b.foodSensitivity && a.patience == b.patience &&
         a.traitFlags == b.traitFlags;
}

void writeGuestProfile(std::ostream &output, const GuestProfileView &profile) {
  output << ei(profile.archetype) << ' ' << profile.budgetPerNightCents << ' '
         << profile.priceSensitivity << ' ' << profile.serviceSensitivity
         << ' ' << profile.cleanlinessSensitivity << ' '
         << profile.noiseSensitivity << ' ' << profile.privacySensitivity
         << ' ' << profile.safetySensitivity << ' '
         << profile.comfortSensitivity << ' ' << profile.foodSensitivity << ' '
         << profile.patience << ' ' << profile.traitFlags;
}

bool readGuestProfile(std::istream &input, GuestProfileView &profile) {
  int archetype{};
  input >> archetype >> profile.budgetPerNightCents >>
      profile.priceSensitivity >> profile.serviceSensitivity >>
      profile.cleanlinessSensitivity >> profile.noiseSensitivity >>
      profile.privacySensitivity >> profile.safetySensitivity >>
      profile.comfortSensitivity >> profile.foodSensitivity >> profile.patience >>
      profile.traitFlags;
  profile.archetype = static_cast<GuestArchetype>(archetype);
  return static_cast<bool>(input) && validGuestProfile(profile);
}

int queueToleranceFor(const GuestProfileView &profile,
                      double baseSeconds = 480) {
  return detail::queueToleranceFor(profile, baseSeconds);
}

bool materialsZero(const ConstructionMaterials &materials) {
  return materials == ConstructionMaterials{};
}
} // namespace

struct Simulation::Impl : BuildingLayout {
  static constexpr std::size_t completedTaskHistoryLimit = 128;

  struct FootprintBounds {
    int left{};
    int top{};
    int rightExclusive{};
    int bottomExclusive{};
  };

  std::uint64_t seed{1};
  std::mt19937_64 rng{1};
  std::int64_t elapsed{}, remainderMillis{};
  EntityId nextId{1};
  std::vector<Room> rooms;
  std::vector<Person> people;
  std::vector<Reservation> reservations;
  std::unordered_map<EntityId, std::size_t> roomIndex;
  std::unordered_map<EntityId, std::size_t> personIndex;
  std::unordered_map<EntityId, std::size_t> reservationIndex;
  std::vector<Reservation> completedReservationHistory;
  std::vector<Task> tasks;
  std::vector<Task> completedTaskHistory;
  std::vector<ReviewView> reviews;
  std::vector<PendingOrder> orders;
  std::vector<ManagerAssignment> managers;
  ConstructionSnapshot construction;
  BuildingSystemsSnapshot buildingSystems;
  InventoryView inventory{24, 48, 36, 24, 8};
  ServiceLogisticsRuntime services{1};
  std::vector<RoomId> managedHousekeepingScratch;
  std::vector<RoomId> workingHousekeepingScratch;
  std::vector<AssetId> managedEngineeringScratch;
  std::vector<AssetId> workingEngineeringScratch;
  std::vector<AssetId> preventiveManagedEngineeringScratch;
  std::vector<AssetId> preventiveWorkingEngineeringScratch;
  struct CachedRoute {
    Position destination;
    Position expectedPosition;
    std::vector<Position> steps;
    std::size_t nextIndex{};
  };
  std::unordered_map<EntityId, CachedRoute> routeCache;
  mutable bool specialTileCacheValid{};
  mutable Position cachedEntrance{-1, -1, -1};
  mutable Position cachedSupply{-1, -1, -1};
  mutable Position cachedFrontDesk{-1, -1, -1};
  mutable bool tileViewCacheValid{};
  mutable std::vector<TileView> cachedTileViews;
  std::vector<PreparedRoomServiceHandoff> pendingRoomServiceHandoffsScratch;
  FoodServiceSystem food;
  EventsSystem events;
  AmenitiesSystem amenities;
  EconomyView economy{2500000};
  double baseDemand{1.5}, turnoverWork{2400}, repairWork{1800},
      checkInWork{300}, hungerRate{10.0 / 60.0}, restLoss{5.0 / 60.0},
      roomConditionLossPerDay{2.5};
  GuestDemandEnvironment guestDemandEnvironment{};
  int utilityPerRoomDayCents{350};
  int onboardingCostCents{0};
  int staffBreakAfterMinutes{0};
  int staffBreakDurationMinutes{30};
  double missedBreakFatiguePerHour{0};
  double missedBreakMoralePerHour{0};
  double trainingSkillGain{5};
  int consumedApplicantDay{-1};
  std::vector<ApplicantId> consumedApplicantIds;
  bool staffOptimizerEnabled{true};

  void configureTutorialFinal05() {
    food.addRecipe({1, "Classic Breakfast", {{"eggs", 2}, {"bread", 2}},
                    FoodStationClass::Oven, 30, 120, 20, 8500, 1800});
    food.addRecipe({2, "Grilled Dinner", {{"protein", 1}, {"produce", 2}},
                    FoodStationClass::Range, 60, 240, 30, 8800, 3200});
    food.addRecipe({3, "House Cocktail", {{"beverage_base", 1}, {"garnish", 1}},
                    FoodStationClass::Bar, 45, 0, 10, 8400, 1600});
    food.setIngredientStock("eggs", 200);
    food.setIngredientStock("bread", 200);
    food.setIngredientStock("protein", 100);
    food.setIngredientStock("produce", 200);
    food.setIngredientStock("beverage_base", 100);
    food.setIngredientStock("garnish", 100);
    food.setStaffCapacity(8);
    food.addStation({1, FoodStationClass::Oven, 3, true});
    food.addStation({2, FoodStationClass::Range, 4, true});
    food.addStation({3, FoodStationClass::Bar, 3, true});
    food.addStation({4, FoodStationClass::Plating, 4, true});
    food.addStation({5, FoodStationClass::ServicePass, 4, true});
    food.addVenue({101, FoodOrderChannel::Breakfast, 48, 360, 630, 20, 45, 30, 20, true});
    food.addVenue({102, FoodOrderChannel::Restaurant, 64, 660, 1380, 20, 60, 30, 30, true});
    food.addVenue({103, FoodOrderChannel::Bar, 32, 960, 120, 15, 30, 20, 20, true});
    events.addFunctionSpace({301, 200, true});
    events.setFoodServiceCapacity(120);
    events.setStaffCapacity(24);
    amenities.addAmenity({201, AmenityType::Gym, 300, 1380, 24, 0, 10000, 10000, 0, 3600, true});
    amenities.addAmenity({202, AmenityType::Spa, 540, 1260, 4, 4, 10000, 10000, 15000, 3600, true});
    amenities.addAmenity({203, AmenityType::Pool, 420, 1320, 36, 2, 10000, 10000, 0, 3600, true});
    food.setElapsedSeconds(elapsed);
    events.setElapsedSeconds(elapsed);
    amenities.setElapsedSeconds(elapsed);
  }

  [[nodiscard]] std::int64_t final05RevenueCents() const noexcept {
    return food.revenueCents() + events.revenueCents() +
           amenities.revenueCents();
  }

  void invalidateTopologyCaches() {
    routeCache.clear();
    specialTileCacheValid = false;
    tileViewCacheValid = false;
  }

  void refreshTileViewCache() const {
    if (tileViewCacheValid)
      return;
    cachedTileViews.clear();
    for (int i = 0; i < static_cast<int>(map.size()); ++i)
      if (map[i] != TileKind::Empty)
        cachedTileViews.push_back(
            {{i / (width * height), i % width, (i / width) % height}, map[i]});
    tileViewCacheValid = true;
  }

  void refreshSpecialTileCache() const {
    if (specialTileCacheValid)
      return;
    cachedEntrance = {-1, -1, -1};
    cachedSupply = {-1, -1, -1};
    cachedFrontDesk = {-1, -1, -1};
    for (int i = 0; i < static_cast<int>(map.size()); ++i) {
      Position position{i / (width * height), i % width,
                        (i / width) % height};
      if (map[i] == TileKind::Entrance && cachedEntrance.floor < 0)
        cachedEntrance = position;
      else if (map[i] == TileKind::SupplyCloset && cachedSupply.floor < 0)
        cachedSupply = position;
      else if (map[i] == TileKind::FrontDesk && cachedFrontDesk.floor < 0)
        cachedFrontDesk = position;
      if (cachedEntrance.floor >= 0 && cachedSupply.floor >= 0 &&
          cachedFrontDesk.floor >= 0)
        break;
    }
    specialTileCacheValid = true;
  }
  std::vector<Position> path(Position from, Position to) const {
    if (!passable(from) || !passable(to))
      return {};
    std::vector<int> prev(map.size(), -1);
    std::queue<Position> q;
    q.push(from);
    prev[index(from)] = index(from);
    while (!q.empty()) {
      const auto p = q.front();
      q.pop();
      if (same(p, to))
        break;
      forEachNeighbor(p, [&](Position next) {
        const auto nextIndex = index(next);
        if (prev[nextIndex] < 0) {
          prev[nextIndex] = index(p);
          q.push(next);
        }
      });
    }
    if (prev[index(to)] < 0)
      return {};
    std::vector<Position> out;
    int cur = index(to), start = index(from);
    while (cur != start) {
      int z = cur / (width * height), rem = cur % (width * height);
      out.push_back({z, rem % width, rem / width});
      cur = prev[cur];
    }
    std::reverse(out.begin(), out.end());
    return out;
  }

  [[nodiscard]] std::optional<Position> nextPathStep(Person &person) {
    if (same(person.position, person.destination)) {
      routeCache.erase(person.id);
      return std::nullopt;
    }

    auto cached = routeCache.find(person.id);
    if (cached == routeCache.end() ||
        !same(cached->second.destination, person.destination) ||
        !same(cached->second.expectedPosition, person.position) ||
        cached->second.nextIndex >= cached->second.steps.size()) {
      auto route = path(person.position, person.destination);
      if (route.empty()) {
        routeCache.erase(person.id);
        return std::nullopt;
      }
      CachedRoute fresh;
      fresh.destination = person.destination;
      fresh.expectedPosition = person.position;
      fresh.steps = std::move(route);
      cached = routeCache.insert_or_assign(person.id, std::move(fresh)).first;
    }

    auto &route = cached->second;
    const auto next = route.steps[route.nextIndex++];
    route.expectedPosition = next;
    if (route.nextIndex >= route.steps.size() ||
        same(next, route.destination))
      routeCache.erase(cached);
    return next;
  }

  void rebuildRoomIndex() {
    roomIndex.clear();
    roomIndex.reserve(rooms.size());
    for (std::size_t i = 0; i < rooms.size(); ++i)
      roomIndex.emplace(rooms[i].id, i);
  }
  void rebuildPersonIndex() {
    personIndex.clear();
    personIndex.reserve(people.size());
    for (std::size_t i = 0; i < people.size(); ++i)
      personIndex.emplace(people[i].id, i);
  }
  void rebuildReservationIndex() {
    reservationIndex.clear();
    reservationIndex.reserve(reservations.size());
    for (std::size_t i = 0; i < reservations.size(); ++i)
      reservationIndex.emplace(reservations[i].id, i);
  }
  void rebuildEntityIndexes() {
    rebuildRoomIndex();
    rebuildPersonIndex();
    rebuildReservationIndex();
  }

  Room *getRoom(EntityId id) {
    const auto it = roomIndex.find(id);
    return it != roomIndex.end() && it->second < rooms.size()
               ? &rooms[it->second]
               : nullptr;
  }
  Person *getPerson(EntityId id) {
    const auto it = personIndex.find(id);
    return it != personIndex.end() && it->second < people.size()
               ? &people[it->second]
               : nullptr;
  }
  Reservation *getReservation(EntityId id) {
    const auto it = reservationIndex.find(id);
    return it != reservationIndex.end() && it->second < reservations.size()
               ? &reservations[it->second]
               : nullptr;
  }
  const Room *getRoom(EntityId id) const {
    const auto it = roomIndex.find(id);
    return it != roomIndex.end() && it->second < rooms.size()
               ? &rooms[it->second]
               : nullptr;
  }
  BuildJobSnapshot *getBuildJob(EntityId id) {
    for (auto &job : construction.buildJobs)
      if (job.id == id)
        return &job;
    return nullptr;
  }
  BuildJobSnapshot *getBuildJobForTask(EntityId taskId) {
    for (auto &job : construction.buildJobs)
      if (job.taskId == taskId)
        return &job;
    return nullptr;
  }
  ElevatorSnapshot *getElevator(EntityId id) {
    for (auto &elevator : buildingSystems.elevators)
      if (elevator.id == id)
        return &elevator;
    return nullptr;
  }
  RoomSystemSnapshot *getRoomSystem(EntityId roomId) {
    for (auto &system : buildingSystems.rooms)
      if (system.roomId == roomId)
        return &system;
    return nullptr;
  }
  Position locate(TileKind kind) const {
    if (kind == TileKind::Entrance || kind == TileKind::SupplyCloset ||
        kind == TileKind::FrontDesk) {
      refreshSpecialTileCache();
      if (kind == TileKind::Entrance)
        return cachedEntrance;
      if (kind == TileKind::SupplyCloset)
        return cachedSupply;
      return cachedFrontDesk;
    }
    for (int i = 0; i < static_cast<int>(map.size()); ++i)
      if (map[i] == kind)
        return {i / (width * height), i % width, (i / width) % height};
    return {-1, -1, -1};
  }
  Position entrance() const { return locate(TileKind::Entrance); }
  Position supply() const { return locate(TileKind::SupplyCloset); }
  Position frontDesk() const { return locate(TileKind::FrontDesk); }
  bool has(TileKind kind) const {
    if (kind == TileKind::Entrance || kind == TileKind::SupplyCloset ||
        kind == TileKind::FrontDesk)
      return locate(kind).floor >= 0;
    return std::find(map.begin(), map.end(), kind) != map.end();
  }

  [[nodiscard]] std::optional<FootprintBounds>
  roomFootprintBounds(int floor, int x, int y, int roomWidth,
                      int roomHeight) const noexcept {
    if (floor < 0 || floor >= floors || roomWidth <= 0 || roomHeight <= 0 ||
        x < 0 || y < 0)
      return std::nullopt;
    const auto right = static_cast<std::int64_t>(x) + roomWidth;
    const auto bottom = static_cast<std::int64_t>(y) + roomHeight;
    if (right > width || bottom > height)
      return std::nullopt;
    return FootprintBounds{x, y, static_cast<int>(right),
                           static_cast<int>(bottom)};
  }

  [[nodiscard]] std::optional<std::int64_t>
  furnishedRoomCost(int roomWidth, int roomHeight) const noexcept {
    if (roomWidth <= 0 || roomHeight <= 0)
      return std::nullopt;
    const auto area =
        static_cast<std::int64_t>(roomWidth) * static_cast<std::int64_t>(roomHeight);
    constexpr std::int64_t CostPerTileCents = 15000;
    if (area > std::numeric_limits<std::int64_t>::max() / CostPerTileCents)
      return std::nullopt;
    return area * CostPerTileCents;
  }

  [[nodiscard]] static bool insidePrefab(const Room &room, Position p) {
    return room.prefab && p.floor == room.floor && p.x >= room.x &&
           p.x < room.x + room.width && p.y >= room.y &&
           p.y < room.y + room.height;
  }
  [[nodiscard]] const Room *roomAt(Position p) const {
    for (const auto &room : rooms)
      if (insidePrefab(room, p) || holdsTile(room.tiles, p))
        return &room;
    return nullptr;
  }
  [[nodiscard]] static bool holdsTile(const std::vector<Position> &tiles,
                                      Position p) {
    return std::binary_search(tiles.begin(), tiles.end(), p,
                              [](Position a, Position b) {
                                return std::tie(a.floor, a.y, a.x) <
                                       std::tie(b.floor, b.y, b.x);
                              });
  }
  // A room somebody has booked, sleeps in or is working on must not change
  // under them.
  [[nodiscard]] bool roomInUse(const Room &room) const {
    return room.reservationId != 0 || room.status == RoomStatus::Reserved ||
           room.status == RoomStatus::Occupied ||
           room.status == RoomStatus::Cleaning ||
           (room.status == RoomStatus::OutOfOrder && !room.closed) ||
           std::any_of(tasks.begin(), tasks.end(), [&](const Task &task) {
             return task.targetId == room.id &&
                    task.status != TaskStatus::Completed;
           });
  }

  // A proposed building together with the rooms it would contain. Nothing in
  // the simulation changes until commitLayout.
  struct LayoutPlan {
    BuildingLayout layout;
    std::vector<ConstructionObjectView> objects;
    std::vector<Room> rooms; // ID 0 marks a room that does not exist yet
    std::vector<EntityId> removed;
    ConstructionReason reason{ConstructionReason::None};
    std::string problem;
  };
  [[nodiscard]] LayoutPlan currentPlan() const {
    LayoutPlan plan;
    plan.layout = *this;
    plan.objects = construction.objects;
    plan.rooms = rooms;
    return plan;
  }
  static void refreshObstacles(LayoutPlan &plan) {
    auto &layout = plan.layout;
    layout.obstacles.assign(layout.map.size(), 0);
    for (const auto &object : plan.objects)
      if (object.blocksMovement)
        for (const auto cell : detail::constructionFootprint(object))
          layout.obstacles[static_cast<std::size_t>(layout.index(cell))] = 1;
  }
  // Walls and doors need something built beside them.
  static void dropLooseEdges(BuildingLayout &layout, Position changed) {
    for (const auto side : {GridSide::North, GridSide::East, GridSide::South,
                            GridSide::West}) {
      const auto beyond = neighborOnSide(changed, side);
      const auto built = [&](Position p) {
        return layout.inside(p) &&
               passableKind(
                   layout.map[static_cast<std::size_t>(layout.index(p))]);
      };
      if (!built(changed) && !built(beyond))
        layout.edges.set(edgeForSide(changed, side), EdgeKind::Open);
    }
  }

  static void describeRoom(Room &room, const RoomRegion &region,
                           const LayoutPlan &plan,
                           const std::vector<bool> &reached) {
    const auto &layout = plan.layout;
    const auto at = [&](Position p) {
      return static_cast<std::size_t>(layout.index(p));
    };
    room.prefab = false;
    room.tiles = region.tiles;
    room.floor = region.tiles.front().floor;
    room.x = room.y = std::numeric_limits<int>::max();
    int right = 0, bottom = 0;
    for (const auto tile : region.tiles) {
      room.x = std::min(room.x, tile.x);
      room.y = std::min(room.y, tile.y);
      right = std::max(right, tile.x);
      bottom = std::max(bottom, tile.y);
    }
    room.width = right - room.x + 1;
    room.height = bottom - room.y + 1;

    // Keep the current door while it still works, then prefer one that guests
    // can reach.
    std::optional<Position> door;
    for (const auto tile : region.doorTiles)
      if (reached[at(tile)] && (!door || same(tile, room.door)))
        door = tile;
    if (!door)
      for (const auto tile : region.doorTiles)
        if (layout.passable(tile) && (!door || same(tile, room.door)))
          door = tile;
    room.door = door.value_or(region.doorTiles.empty()
                                  ? region.tiles.front()
                                  : region.doorTiles.front());
    room.reachable = door && reached[at(*door)];

    // Where someone who came through that door can stand.
    std::vector<Position> standing;
    std::unordered_set<std::size_t> stood;
    if (door) {
      standing.push_back(*door);
      stood.insert(at(*door));
      for (std::size_t next = 0; next < standing.size(); ++next)
        layout.forEachNeighbor(standing[next], [&](Position tile) {
          if (holdsTile(region.tiles, tile) && stood.insert(at(tile)).second)
            standing.push_back(tile);
        });
    }

    int toilets = 0, sinks = 0, bathing = 0, lights = 0;
    room.beds = room.capacity = 0;
    bool usable = true;
    constexpr GridSide sides[] = {GridSide::North, GridSide::East,
                                  GridSide::South, GridSide::West};
    for (const auto &object : plan.objects) {
      if (object.origin.floor != room.floor)
        continue;
      const auto *definition = detail::constructionDefinition(object.typeId);
      if (!definition || !definition->required())
        continue;
      const auto footprint = detail::constructionFootprint(object);
      if (definition->support == ConstructionSupport::Wall) {
        // A fixture on a solid wall serves the rooms it faces.
        for (const auto side : sides)
          if (holdsTile(region.tiles, neighborOnSide(object.origin, side)) &&
              layout.edges.at(edgeForSide(object.origin, side)) ==
                  EdgeKind::Open) {
            lights += definition->light;
            break;
          }
        continue;
      }
      if (!std::all_of(footprint.begin(), footprint.end(), [&](Position cell) {
            return holdsTile(region.tiles, cell);
          }))
        continue;
      room.beds += definition->sleeps > 0;
      room.capacity += definition->sleeps;
      toilets += definition->toilet;
      sinks += definition->sink;
      bathing += definition->bathing;
      lights += definition->light;
      usable &= std::any_of(
          footprint.begin(), footprint.end(), [&](Position cell) {
            if (stood.contains(at(cell)))
              return true;
            return std::any_of(
                std::begin(sides), std::end(sides), [&](GridSide side) {
                  const auto beside = neighborOnSide(cell, side);
                  return layout.inside(beside) && stood.contains(at(beside)) &&
                         layout.edges.at(edgeForSide(cell, side)) ==
                             EdgeKind::Open;
                });
          });
    }
    room.baths = std::min({toilets, sinks, bathing});

    room.diagnostics.clear();
    const auto need = [&](bool present, const char *message) {
      if (!present)
        room.diagnostics.emplace_back(message);
    };
    need(room.beds > 0, "Missing a bed");
    need(toilets > 0, "Missing a toilet");
    need(sinks > 0, "Missing a sink");
    need(bathing > 0, "Missing a shower or bath");
    need(lights > 0, "Missing a light");
    need(!region.doorTiles.empty(), "Missing a door entrance");
    need(room.reachable, "Room is unreachable");
    need(usable || !door, "Required object is unreachable");
  }

  // Works out the rooms of plan.layout, starting from plan.rooms.
  void planRooms(LayoutPlan &plan) const {
    const auto &layout = plan.layout;
    Position start{-1, -1, -1};
    if (const auto found =
            std::find(layout.map.begin(), layout.map.end(), TileKind::Entrance);
        found != layout.map.end()) {
      const auto cell = static_cast<int>(found - layout.map.begin());
      start = {cell / (width * height), cell % width, (cell / width) % height};
    }
    const auto reached = layout.reachableFrom(start);

    std::unordered_map<EntityId, RoomRegion> kept;
    std::vector<RoomRegion> fresh;
    for (int floor = 0; floor < floors; ++floor) {
      std::vector<PrefabFootprint> prefabs;
      std::vector<KnownRegion> known;
      for (const auto &room : plan.rooms)
        if (room.floor == floor) {
          if (room.prefab)
            prefabs.push_back({room.x, room.y, room.width, room.height});
          else
            known.push_back({room.id, room.tiles});
        }
      auto regions = detectRegions(layout, floor, prefabs);
      const auto ids = matchRegions(known, regions);
      for (std::size_t i = 0; i < regions.size(); ++i)
        if (ids[i] != 0)
          kept.emplace(ids[i], std::move(regions[i]));
        else
          fresh.push_back(std::move(regions[i]));
    }

    std::vector<Room> next;
    next.reserve(plan.rooms.size() + fresh.size());
    for (auto &room : plan.rooms) {
      if (room.prefab) {
        room.reachable =
            layout.inside(room.door) &&
            reached[static_cast<std::size_t>(layout.index(room.door))] &&
            !same(start, room.door);
        if (!room.closed && room.status == RoomStatus::Incomplete &&
            room.reachable)
          room.status = RoomStatus::VacantReady;
      } else if (const auto region = kept.find(room.id);
                 region != kept.end()) {
        describeRoom(room, region->second, plan, reached);
        settleStatus(room);
      } else {
        plan.removed.push_back(room.id);
        continue;
      }
      next.push_back(std::move(room));
    }
    for (const auto &region : fresh) {
      Room room;
      room.cleanliness = room.condition = 100;
      room.nightlyRateCents = 12000;
      room.nightlyRate = 120;
      describeRoom(room, region, plan, reached);
      room.name = freeRoomName(room.floor, next);
      settleStatus(room);
      next.push_back(std::move(room));
    }
    plan.rooms = std::move(next);
  }
  static void settleStatus(Room &room) {
    if (!room.diagnostics.empty()) {
      if (room.status == RoomStatus::VacantReady ||
          room.status == RoomStatus::VacantDirty)
        room.status = RoomStatus::Incomplete;
    } else if (room.status == RoomStatus::Incomplete) {
      room.status = room.cleanliness >= 70 ? RoomStatus::VacantReady
                                           : RoomStatus::VacantDirty;
    }
  }
  static std::string freeRoomName(int floor, const std::vector<Room> &taken) {
    for (int number = (floor + 1) * 100 + 1;; ++number) {
      const auto name = "Room " + std::to_string(number);
      if (std::none_of(taken.begin(), taken.end(), [&](const Room &room) {
            return room.name == name || "Room " + room.name == name;
          }))
        return name;
    }
  }

  // Sets plan.problem if the change would disturb a room in use or, for walls
  // and furniture, cut people or the front of house off from the entrance.
  void checkPlan(LayoutPlan &plan, bool keepAccess) const {
    const auto refuse = [&](ConstructionReason reason, const char *message) {
      plan.reason = reason;
      plan.problem = message;
    };
    for (const auto &room : rooms) {
      if (room.prefab && !keepAccess)
        continue;
      if (!roomInUse(room))
        continue;
      const auto after =
          std::find_if(plan.rooms.begin(), plan.rooms.end(),
                       [&](const Room &next) { return next.id == room.id; });
      if (after == plan.rooms.end() || (room.reachable && !after->reachable) ||
          (!room.prefab &&
           (after->tiles != room.tiles || !same(after->door, room.door) ||
            after->capacity < room.capacity || after->baths < room.baths ||
            (room.diagnostics.empty() && !after->diagnostics.empty())))) {
        refuse(ConstructionReason::RoomOccupied,
               "Room geometry cannot invalidate an occupied or reserved room");
        return;
      }
    }
    if (!plan.removed.empty()) {
      auto staged = services;
      for (const auto id : plan.removed)
        if (!staged.retireRoomAndAsset(id)) {
          refuse(ConstructionReason::ActiveDependency,
                 "Complete housekeeping or engineering work first");
          return;
        }
    }
    if (!keepAccess)
      return;
    const auto before = reachableFrom(entrance());
    const auto after = plan.layout.reachableFrom(entrance());
    const auto cutOff = [&](Position p) {
      const auto at = static_cast<std::size_t>(index(p));
      return inside(p) && before[at] && !after[at];
    };
    if (cutOff(frontDesk()) || cutOff(supply()) ||
        std::any_of(people.begin(), people.end(), [&](const Person &person) {
          return person.state != PersonState::CheckedOut &&
                 cutOff(person.position);
        }))
      refuse(ConstructionReason::AccessObstructed,
             "That would cut people, reception or supplies off from the "
             "entrance");
  }

  void commitLayout(LayoutPlan &&plan) {
    static_cast<BuildingLayout &>(*this) = std::move(plan.layout);
    construction.objects = std::move(plan.objects);
    for (const auto id : plan.removed) {
      if (!services.retireRoomAndAsset(id))
        throw std::logic_error("room retired while still in service");
      removeRoomSystems(id);
    }
    rooms = std::move(plan.rooms);
    for (auto &room : rooms) {
      if (room.id != 0)
        continue;
      room.id = nextId++;
      registerRoomServices(room);
    }
    rebuildRoomIndex();
    invalidateTopologyCaches();
  }
  void registerRoomServices(const Room &room) {
    services.registerRoom(room.id, room.status == RoomStatus::VacantReady
                                       ? ServiceRoomStatus::Ready
                                       : ServiceRoomStatus::Blocked);
    services.registerAsset(
        room.id,
        std::clamp(static_cast<int>(std::llround(room.condition * 100.0)), 0,
                   10000));
  }

  [[nodiscard]] CommandResult
  validateBuildTile(Position p, TileKind k, LayoutPlan *planned = nullptr) const {
    if (!inside(p) || ei(k) < ei(TileKind::Empty) || ei(k) > ei(TileKind::Lobby))
      return {false, "Tile or type is invalid"};
    const auto old = map[index(p)];
    if (old == TileKind::Entrance && k != TileKind::Entrance)
      return {false, "The hotel entrance cannot be removed"};
    if (k == TileKind::Entrance && old != TileKind::Entrance &&
        has(TileKind::Entrance))
      return {false, "The hotel already has a main entrance"};
    if (old == TileKind::FrontDesk && k != TileKind::FrontDesk &&
        std::any_of(people.begin(), people.end(), [](const auto &person) {
          return person.kind == PersonKind::Guest &&
                 person.state != PersonState::CheckedOut;
        }))
      return {false, "Reception is required while guests are on property"};
    if (old == TileKind::SupplyCloset && k != TileKind::SupplyCloset &&
        std::any_of(tasks.begin(), tasks.end(), [](const auto &task) {
          return task.kind == TaskKind::Turnover && !task.resourcesClaimed &&
                 task.status != TaskStatus::Completed;
        }))
      return {false, "Supply closet is required by an active turnover"};
    if (!passableKind(k) &&
        std::any_of(people.begin(), people.end(),
                    [&](const auto &person) { return same(person.position, p); }))
      return {false, "A person is standing on this tile"};
    for (const auto &room : rooms)
      if (insidePrefab(room, p))
        return {false, "Use room commands to alter a room"};
    if (old == k)
      return {true, "Tile unchanged"};
    if (economy.cashCents < 500)
      return {false, "Insufficient cash for construction"};
    for (const auto &object : construction.objects) {
      const auto *definition = detail::constructionDefinition(object.typeId);
      const auto cells = detail::constructionFootprint(object);
      if (definition &&
          std::find(cells.begin(), cells.end(), p) != cells.end() &&
          (definition->support == ConstructionSupport::Wall
               ? k != TileKind::Wall
               : !passableKind(k)))
        return {false, "Remove the furniture on this tile first"};
    }
    auto plan = currentPlan();
    plan.layout.map[static_cast<std::size_t>(index(p))] = k;
    dropLooseEdges(plan.layout, p);
    planRooms(plan);
    checkPlan(plan, false);
    if (!plan.problem.empty())
      return {false, plan.problem};
    if (planned)
      *planned = std::move(plan);
    return {true, "Tile placement valid"};
  }

  [[nodiscard]] CommandResult
  validateBuildFurnishedRoom(const RoomBlueprint &b,
                             LayoutPlan *planned = nullptr) const {
    if (b.width < 3 || b.height < 3 || b.beds < 1 || b.baths < 1 ||
        !std::isfinite(b.nightlyRate) || b.nightlyRate <= 0 ||
        b.nightlyRate > 5000)
      return {false,
              "Room requires a 3x3 footprint, bed, bath, and positive rate"};

    const auto bounds =
        roomFootprintBounds(b.floor, b.x, b.y, b.width, b.height);
    if (!bounds)
      return {false, "Room footprint outside property"};

    const auto doorX = static_cast<std::int64_t>(b.door.x);
    const auto doorY = static_cast<std::int64_t>(b.door.y);
    if (b.door.floor != b.floor || doorX < bounds->left ||
        doorX >= bounds->rightExclusive || doorY < bounds->top ||
        doorY >= bounds->bottomExclusive ||
        (doorX != bounds->left && doorX != bounds->rightExclusive - 1 &&
         doorY != bounds->top && doorY != bounds->bottomExclusive - 1))
      return {false, "Door must lie on room perimeter"};

    for (const auto &room : rooms) {
      const auto roomRight =
          static_cast<std::int64_t>(room.x) + room.width;
      const auto roomBottom =
          static_cast<std::int64_t>(room.y) + room.height;
      if (room.prefab && room.floor == b.floor && bounds->left < roomRight &&
          bounds->rightExclusive > room.x && bounds->top < roomBottom &&
          bounds->bottomExclusive > room.y)
        return {false, "Room overlaps another room"};
    }

    for (int y = bounds->top; y < bounds->bottomExclusive; ++y)
      for (int x = bounds->left; x < bounds->rightExclusive; ++x)
        if (map[index({b.floor, x, y})] != TileKind::Empty)
          return {false, "Room footprint contains existing construction"};

    const auto cost = furnishedRoomCost(b.width, b.height);
    if (!cost)
      return {false, "Room construction cost exceeds supported range"};
    if (economy.cashCents < *cost)
      return {false, "Insufficient cash for furnished room construction"};

    auto plan = currentPlan();
    for (int y = bounds->top; y < bounds->bottomExclusive; ++y)
      for (int x = bounds->left; x < bounds->rightExclusive; ++x) {
        const Position p{b.floor, x, y};
        const bool edge = x == bounds->left || x == bounds->rightExclusive - 1 ||
                          y == bounds->top || y == bounds->bottomExclusive - 1;
        plan.layout.map[static_cast<std::size_t>(index(p))] =
            same(p, b.door) ? TileKind::Door
            : edge          ? TileKind::Wall
                            : TileKind::Floor;
      }
    plan.layout.map[static_cast<std::size_t>(
        index({b.floor, b.x + 1, b.y + 1}))] = TileKind::Bathroom;
    Room room;
    room.name = b.name;
    room.door = b.door;
    room.floor = b.floor;
    room.x = b.x;
    room.y = b.y;
    room.width = b.width;
    room.height = b.height;
    room.beds = b.beds;
    room.baths = b.baths;
    room.capacity = prefabCapacity(b.beds);
    room.nightlyRateCents =
        static_cast<std::int64_t>(std::llround(b.nightlyRate * 100));
    room.nightlyRate = room.nightlyRateCents / 100.0;
    room.cleanliness = 100;
    room.condition = 100;
    plan.rooms.push_back(std::move(room));
    planRooms(plan);
    checkPlan(plan, false);
    if (!plan.problem.empty())
      return {false, plan.problem};
    if (planned)
      *planned = std::move(plan);
    return {true, "Furnished room placement valid"};
  }

  // Built-in beds are doubles.
  static int prefabCapacity(int beds) noexcept {
    return static_cast<int>(
        std::min<std::int64_t>(std::int64_t{beds} * 2, 1000));
  }
  [[nodiscard]] bool hasActiveTask(TaskKind kind, EntityId target) const {
    return std::any_of(tasks.begin(), tasks.end(), [&](const auto &task) {
      return task.targetId == target && task.kind == kind &&
             task.status != TaskStatus::Completed;
    });
  }

  EntityId createTask(TaskKind kind, EntityId target, Position pos, double work) {
    for (auto &existing : tasks)
      if (existing.targetId == target && existing.kind == kind &&
          existing.status != TaskStatus::Completed)
        return existing.id;
    Task t;
    t.id = nextId++;
    t.kind = kind;
    t.targetId = target;
    t.target = pos;
    t.total = t.workRemainingSeconds = work;
    tasks.push_back(t);
    return t.id;
  }

  [[nodiscard]] bool createRoomTask(TaskKind kind, EntityId target,
                                    Position pos, double work) {
    if (kind != TaskKind::Turnover && kind != TaskKind::Repair)
      return false;

    // An existing physical task already represents this lifecycle. Do not
    // create a second FINAL-04 job merely because its faster service pipeline
    // happened to finish first.
    if (hasActiveTask(kind, target))
      return true;

    auto stagedServices = services;
    const bool serviceAccepted =
        kind == TaskKind::Turnover
            ? stagedServices.requestRoomTurn(target) != 0
            : stagedServices.createWorkOrder(target, WorkOrderType::Corrective) !=
                  0;
    if (!serviceAccepted)
      return false;

    services = std::move(stagedServices);
    createTask(kind, target, pos, work);
    return true;
  }
  bool objectRemovedBy(const ConstructionObjectView &object,
                       const ConstructionCommand &command) const {
    return std::find(command.removeObjectIds.begin(),
                     command.removeObjectIds.end(),
                     object.id) != command.removeObjectIds.end();
  }
  bool objectOccupies(Position position, const ConstructionCommand &command) const {
    for (const auto &object : construction.objects) {
      if (objectRemovedBy(object, command))
        continue;
      const auto *definition = detail::constructionDefinition(object.typeId);
      if (!definition)
        continue;
      ConstructionPlacement placed{object.typeId, object.origin,
                                   object.rotationQuarterTurns};
      for (const auto cell : detail::constructionFootprint(placed, *definition))
        if (same(cell, position))
          return true;
    }
    return false;
  }
  bool reservedByOtherBuild(Position position, EntityId ignoredJob) const {
    for (const auto &job : construction.buildJobs) {
      if (job.id == ignoredJob || job.state == BuildJobState::Completed ||
          job.state == BuildJobState::Cancelled)
        continue;
      for (const auto &placement : job.construction.placements) {
        const auto *definition = detail::constructionDefinition(placement.typeId);
        if (!definition)
          continue;
        for (const auto cell :
             detail::constructionFootprint(placement, *definition))
          if (same(cell, position))
            return true;
      }
    }
    return false;
  }
  ConstructionPreview validateConstruction(const ConstructionCommand &command,
                                             EntityId ignoredJob = 0,
                                             bool checkCash = true,
                                             LayoutPlan *planned = nullptr) const {
    ConstructionPreview result;
    const auto refuse = [&](ConstructionReason reason, std::string message) {
      result.reason = reason;
      result.message = std::move(message);
      return result;
    };
    if (command.placements.empty() && command.removeObjectIds.empty() &&
        command.edges.empty()) {
      result.reason = ConstructionReason::InvalidCommand;
      result.message = "Construction command is empty";
      return result;
    }
    std::unordered_set<EntityId> removalIds;
    for (const auto id : command.removeObjectIds) {
      if (!removalIds.insert(id).second) {
        result.reason = ConstructionReason::InvalidCommand;
        result.message = "Construction removal list contains duplicates";
        return result;
      }
      const auto found = std::find_if(
          construction.objects.begin(), construction.objects.end(),
          [&](const ConstructionObjectView &object) { return object.id == id; });
      if (found == construction.objects.end()) {
        result.reason = ConstructionReason::ObjectNotFound;
        result.message = "Construction object does not exist";
        return result;
      }
      if (const auto *room = roomAt(found->origin);
          room && !room->prefab && roomInUse(*room))
        return refuse(ConstructionReason::RoomOccupied,
                      "Occupied or reserved room cannot be altered");
    }

    auto plan = currentPlan();
    std::erase_if(plan.objects, [&](const ConstructionObjectView &object) {
      return removalIds.contains(object.id);
    });

    std::unordered_set<int> commandCells;
    std::int64_t cost = 0;
    bool edgesChanged = false;
    for (std::size_t i = 0; i < command.edges.size(); ++i) {
      const auto &change = command.edges[i];
      if (ei(change.kind) > ei(EdgeKind::Door) ||
          std::any_of(command.edges.begin(), command.edges.begin() + i,
                      [&](const ConstructionEdgeView &earlier) {
                        return earlier.edge == change.edge;
                      }))
        return refuse(ConstructionReason::InvalidCommand,
                      "Wall or door change is invalid");
      if (!edges.valid(change.edge))
        return refuse(ConstructionReason::OutsideProperty,
                      "Wall or door is outside the property");
      if (edgeReservedByOtherBuild(change.edge, ignoredJob))
        return refuse(ConstructionReason::OccupiedFootprint,
                      "Another build job is working on this wall");
      if (edges.at(change.edge) == change.kind)
        continue;
      const auto [before, after] = tilesBesideEdge(change.edge);
      const auto built = [&](Position p) {
        return inside(p) && passableKind(map[index(p)]);
      };
      if (!built(before) && !built(after))
        return refuse(ConstructionReason::InvalidSupport,
                      "Build floor beside a wall or door first");
      if (std::any_of(rooms.begin(), rooms.end(), [&](const Room &room) {
            return insidePrefab(room, before) && insidePrefab(room, after);
          }))
        return refuse(ConstructionReason::InvalidSupport,
                      "Furnished rooms keep their own layout");
      edgesChanged = true;
      plan.layout.edges.set(change.edge, change.kind);
      cost += change.kind == EdgeKind::Wall   ? detail::wallCostCents
              : change.kind == EdgeKind::Door ? detail::doorCostCents
                                              : 0;
    }
    if (!edgesChanged && command.placements.empty() &&
        command.removeObjectIds.empty())
      return refuse(ConstructionReason::InvalidCommand, "Nothing would change");
    for (const auto &placement : command.placements) {
      const auto *definition = detail::constructionDefinition(placement.typeId);
      if (!definition) {
        result.reason = ConstructionReason::UnknownType;
        result.message = "Unknown construction object type";
        return result;
      }
      if (definition->costCents < 0 ||
          cost > std::numeric_limits<std::int64_t>::max() -
                     definition->costCents) {
        result.reason = ConstructionReason::InvalidCommand;
        result.message = "Construction cost is invalid";
        return result;
      }
      cost += definition->costCents;
      const auto footprint = detail::constructionFootprint(placement, *definition);
      for (const auto cell : footprint) {
        if (!inside(cell)) {
          result.reason = ConstructionReason::OutsideProperty;
          result.message = "Object footprint is outside the property";
          return result;
        }
        const auto support = map[index(cell)];
        const bool supported =
            definition->support == ConstructionSupport::Wall
                ? support == TileKind::Wall
                : passableKind(support);
        if (!supported) {
          result.reason = ConstructionReason::InvalidSupport;
          result.message = "Object requires a different structural support";
          return result;
        }
        if (const auto *room = roomAt(cell);
            room && (room->status == RoomStatus::Occupied ||
                     room->status == RoomStatus::Reserved))
          return refuse(ConstructionReason::RoomOccupied,
                        "Occupied or reserved room cannot be altered");
        if (objectOccupies(cell, command) ||
            reservedByOtherBuild(cell, ignoredJob) ||
            !commandCells.insert(index(cell)).second) {
          result.reason = ConstructionReason::OccupiedFootprint;
          result.message = "Object footprint is already occupied";
          return result;
        }
        if (definition->blocksMovement &&
            std::any_of(people.begin(), people.end(), [&](const Person &person) {
              return same(person.position, cell);
            })) {
          result.reason = ConstructionReason::AccessObstructed;
          result.message = "A person is standing in the object footprint";
          return result;
        }
      }
      if (definition->requiresAccess) {
        bool accessible = false;
        for (const auto cell : footprint) {
          for (const auto side : {GridSide::East, GridSide::West,
                                  GridSide::South, GridSide::North}) {
            const auto adjacent = neighborOnSide(cell, side);
            // Furniture being removed no longer stands in the way.
            if (inside(adjacent) && passableKind(map[index(adjacent)]) &&
                plan.layout.edges.at(edgeForSide(cell, side)) ==
                    EdgeKind::Open &&
                !objectOccupies(adjacent, command))
              accessible = true;
          }
        }
        if (!accessible) {
          result.reason = ConstructionReason::AccessObstructed;
          result.message = "Object has no usable access edge";
          return result;
        }
      }
      plan.objects.push_back(placedObject(placement, *definition));
    }
    result.costCents = cost;
    if (checkCash && economy.cashCents < cost) {
      result.reason = ConstructionReason::InsufficientCash;
      result.message = "Insufficient cash for construction";
      return result;
    }
    for (const auto &object : plan.objects)
      for (const auto cell : detail::constructionFootprint(object))
        for (const auto side : {GridSide::East, GridSide::South}) {
          const auto next = neighborOnSide(cell, side);
          if (next.x < object.origin.x + object.width &&
              next.y < object.origin.y + object.height &&
              plan.layout.edges.at(edgeForSide(cell, side)) != EdgeKind::Open)
            return refuse(ConstructionReason::OccupiedFootprint,
                          "A wall or door would cut through furniture");
        }
    refreshObstacles(plan);
    planRooms(plan);
    checkPlan(plan, true);
    if (!plan.problem.empty())
      return refuse(plan.reason, plan.problem);
    if (planned)
      *planned = std::move(plan);
    result.valid = true;
    result.reason = ConstructionReason::None;
    result.message = "Construction placement is valid";
    return result;
  }
  static ConstructionObjectView
  placedObject(const ConstructionPlacement &placement,
               const detail::ConstructionDefinition &definition) {
    const int rotation =
        detail::normalizedQuarterTurns(placement.rotationQuarterTurns);
    ConstructionObjectView object;
    object.typeId = placement.typeId;
    object.origin = placement.origin;
    object.rotationQuarterTurns = rotation;
    object.width = rotation % 2 == 0 ? definition.width : definition.height;
    object.height = rotation % 2 == 0 ? definition.height : definition.width;
    object.blocksMovement = definition.blocksMovement;
    return object;
  }
  bool edgeReservedByOtherBuild(GridEdge edge, EntityId ignoredJob) const {
    return std::any_of(
        construction.buildJobs.begin(), construction.buildJobs.end(),
        [&](const BuildJobSnapshot &job) {
          return job.id != ignoredJob &&
                 job.state != BuildJobState::Completed &&
                 job.state != BuildJobState::Cancelled &&
                 std::any_of(job.construction.edges.begin(),
                             job.construction.edges.end(),
                             [&](const ConstructionEdgeView &change) {
                               return change.edge == edge;
                             });
        });
  }
  ConstructionResult commitConstruction(const ConstructionCommand &command,
                                        bool chargeCash,
                                        EntityId ignoredJob = 0) {
    LayoutPlan plan;
    const auto preview =
        validateConstruction(command, ignoredJob, chargeCash, &plan);
    if (!preview.valid)
      return {false, preview.reason, preview.costCents, preview.message, {}};
    ConstructionResult result;
    result.ok = true;
    result.costCents = preview.costCents;
    result.message = "Construction committed";
    for (auto &object : plan.objects)
      if (object.id == 0) {
        object.id = nextId++;
        result.objectIds.push_back(object.id);
      }
    commitLayout(std::move(plan));
    if (chargeCash) {
      economy.cashCents -= preview.costCents;
      economy.constructionCostCents += preview.costCents;
    }
    return result;
  }

  UtilityNodeSnapshot *utilitySource(UtilityKind kind) {
    for (auto &node : buildingSystems.utilityNodes)
      if (node.kind == kind && node.source)
        return &node;
    return nullptr;
  }
  UtilityNodeSnapshot *roomUtilityNode(EntityId roomId, UtilityKind kind) {
    for (auto &node : buildingSystems.utilityNodes)
      if (node.kind == kind && !node.source && node.roomId == roomId)
        return &node;
    return nullptr;
  }
  UtilityNodeSnapshot &ensureUtilitySource(UtilityKind kind) {
    if (auto *source = utilitySource(kind))
      return *source;
    UtilityNodeSnapshot node;
    node.id = nextId++;
    node.kind = kind;
    node.source = true;
    node.capacity = 1'000'000;
    buildingSystems.utilityNodes.push_back(node);
    return buildingSystems.utilityNodes.back();
  }
  RoomSystemSnapshot &ensureRoomSystem(EntityId roomId) {
    if (auto *system = getRoomSystem(roomId))
      return *system;
    RoomSystemSnapshot system;
    system.roomId = roomId;
    buildingSystems.rooms.push_back(system);
    return buildingSystems.rooms.back();
  }
  void setRoomUtilityInternal(EntityId roomId, UtilityKind kind,
                              bool connected) {
    ensureRoomSystem(roomId);
    auto *node = roomUtilityNode(roomId, kind);
    if (!node) {
      UtilityNodeSnapshot created;
      created.id = nextId++;
      created.kind = kind;
      created.roomId = roomId;
      created.load = 1;
      buildingSystems.utilityNodes.push_back(created);
      node = &buildingSystems.utilityNodes.back();
    }
    const EntityId roomNodeId = node->id;
    buildingSystems.utilityEdges.erase(
        std::remove_if(buildingSystems.utilityEdges.begin(),
                       buildingSystems.utilityEdges.end(),
                       [&](const UtilityEdgeSnapshot &edge) {
                         return edge.from == roomNodeId || edge.to == roomNodeId;
                       }),
        buildingSystems.utilityEdges.end());
    if (connected) {
      const EntityId sourceId = ensureUtilitySource(kind).id;
      buildingSystems.utilityEdges.push_back({sourceId, roomNodeId});
    }
    detail::refreshRoomUtilityFlags(buildingSystems);
  }
  void initializeLegacyRoomSystems(EntityId roomId) {
    auto &system = ensureRoomSystem(roomId);
    system.egress = true;
    system.accessible = true;
    setRoomUtilityInternal(roomId, UtilityKind::Power, true);
    setRoomUtilityInternal(roomId, UtilityKind::Water, true);
  }
  void removeRoomSystems(EntityId roomId) {
    std::unordered_set<EntityId> removedNodes;
    for (const auto &node : buildingSystems.utilityNodes)
      if (!node.source && node.roomId == roomId)
        removedNodes.insert(node.id);
    buildingSystems.utilityEdges.erase(
        std::remove_if(buildingSystems.utilityEdges.begin(),
                       buildingSystems.utilityEdges.end(),
                       [&](const UtilityEdgeSnapshot &edge) {
                         return removedNodes.contains(edge.from) ||
                                removedNodes.contains(edge.to);
                       }),
        buildingSystems.utilityEdges.end());
    buildingSystems.utilityNodes.erase(
        std::remove_if(buildingSystems.utilityNodes.begin(),
                       buildingSystems.utilityNodes.end(),
                       [&](const UtilityNodeSnapshot &node) {
                         return !node.source && node.roomId == roomId;
                       }),
        buildingSystems.utilityNodes.end());
    buildingSystems.rooms.erase(
        std::remove_if(buildingSystems.rooms.begin(), buildingSystems.rooms.end(),
                       [&](const RoomSystemSnapshot &room) {
                         return room.roomId == roomId;
                       }),
        buildingSystems.rooms.end());
    detail::refreshRoomUtilityFlags(buildingSystems);
  }

  Position buildWorkTarget(const BuildJobSnapshot &job) const {
    std::vector<Position> footprint;
    for (const auto &placement : job.construction.placements) {
      const auto *definition = detail::constructionDefinition(placement.typeId);
      if (!definition)
        continue;
      const auto cells = detail::constructionFootprint(placement, *definition);
      footprint.insert(footprint.end(), cells.begin(), cells.end());
    }
    for (const auto id : job.construction.removeObjectIds) {
      const auto object = std::find_if(
          construction.objects.begin(), construction.objects.end(),
          [&](const ConstructionObjectView &candidate) { return candidate.id == id; });
      if (object == construction.objects.end())
        continue;
      const auto *definition = detail::constructionDefinition(object->typeId);
      if (!definition)
        continue;
      ConstructionPlacement placement{object->typeId, object->origin,
                                      object->rotationQuarterTurns};
      const auto cells = detail::constructionFootprint(placement, *definition);
      footprint.insert(footprint.end(), cells.begin(), cells.end());
    }
    Position best{-1, -1, -1};
    if (footprint.empty()) {
      // Walls and doors are worked on from whichever side staff can reach.
      const auto reached = reachableFrom(entrance());
      for (const auto &change : job.construction.edges) {
        const auto [before, after] = tilesBesideEdge(change.edge);
        for (const auto side : {before, after})
          if (inside(side) && reached[static_cast<std::size_t>(index(side))])
            return side;
      }
      return job.construction.edges.empty() ? entrance() : best;
    }
    constexpr std::array<std::array<int, 2>, 4> offsets{{
        {{1, 0}}, {{-1, 0}}, {{0, 1}}, {{0, -1}}}};
    for (const auto cell : footprint)
      for (const auto offset : offsets) {
        const Position candidate{cell.floor, cell.x + offset[0],
                                 cell.y + offset[1]};
        if (!inside(candidate) || !passable(candidate) ||
            std::find(footprint.begin(), footprint.end(), candidate) !=
                footprint.end() ||
            objectOccupies(candidate, job.construction) ||
            reservedByOtherBuild(candidate, job.id))
          continue;
        if (best.floor < 0 || candidate.floor < best.floor ||
            (candidate.floor == best.floor && candidate.y < best.y) ||
            (candidate.floor == best.floor && candidate.y == best.y &&
             candidate.x < best.x))
          best = candidate;
      }
    return best;
  }

  void tryReserveBuildMaterials(BuildJobSnapshot &job) {
    if (job.state != BuildJobState::WaitingForMaterials &&
        job.state != BuildJobState::Blocked)
      return;
    if (job.materialsConsumed)
      return;
    const Position target = buildWorkTarget(job);
    if (!inside(target)) {
      job.state = BuildJobState::Blocked;
      job.blockedReason = "Build site has no usable work edge";
      return;
    }
    const auto required = detail::constructionMaterialsFor(job.construction);
    if (!detail::hasMaterials(construction.availableMaterials, required)) {
      job.state = BuildJobState::WaitingForMaterials;
      job.blockedReason.clear();
      return;
    }
    detail::subtractMaterials(construction.availableMaterials, required);
    detail::addMaterials(construction.reservedMaterials, required);
    job.reservedMaterials = required;
    job.state = BuildJobState::ReadyForLabor;
    job.blockedReason.clear();
    job.taskId = createTask(TaskKind::Build, job.id, target, job.workSeconds);
  }
  void refreshBuildJobs() {
    for (auto &job : construction.buildJobs) {
      tryReserveBuildMaterials(job);
      // Finished work that was only waiting for somebody to step aside.
      if (job.state == BuildJobState::Blocked && job.materialsConsumed &&
          elapsed % 60 == 0)
        finishBuildJob(job);
    }
  }
  void markBuildStarted(Task &task) {
    if (task.kind != TaskKind::Build)
      return;
    if (auto *job = getBuildJobForTask(task.id)) {
      if (!job->materialsConsumed) {
        detail::subtractMaterials(construction.reservedMaterials,
                                  job->reservedMaterials);
        job->materialsConsumed = true;
      }
      job->state = BuildJobState::Building;
    }
  }
  void completeBuildJob(Task &task) {
    auto *job = getBuildJobForTask(task.id);
    if (job)
      finishBuildJob(*job);
  }
  void finishBuildJob(BuildJobSnapshot &job) {
    const auto result = commitConstruction(job.construction, false, job.id);
    if (!result.ok) {
      job.state = BuildJobState::Blocked;
      job.blockedReason = result.message;
      return;
    }
    job.state = BuildJobState::Completed;
    job.blockedReason.clear();
  }

  void hourlyBookings(int day, int hour) {
    if (!has(TileKind::Entrance) || !has(TileKind::FrontDesk))
      return;
    std::vector<Room *> free;
    for (auto &r : rooms)
      if (!r.closed && r.status == RoomStatus::VacantReady && r.reachable)
        free.push_back(&r);
    std::mt19937_64 bookingOrderRandom(
        mixedSeed(seed, static_cast<std::uint64_t>(day),
                  static_cast<std::uint64_t>(hour), 0, 0x424f4f4b4f524445ULL));
    std::shuffle(free.begin(), free.end(), bookingOrderRandom);

    const int arrivalDay = day + (hour > 15 ? 1 : 0);
    GuestArchetypeContext bookingContext;
    bookingContext.weekday = arrivalDay % 7;
    bookingContext.hotelStars = economy.stars;
    bookingContext.hotelReputation =
        static_cast<int>(std::clamp(std::lround(economy.reputation), 0L, 100L));
    bookingContext.seasonMultiplierBasisPoints =
        guestDemandEnvironment.seasonMultiplierBasisPoints;
    bookingContext.locationScore = guestDemandEnvironment.locationScore;

    const auto amenitySnapshot = amenities.snapshot();
    for (const auto &amenity : amenitySnapshot.amenities) {
      if (amenity.cleanliness < 3000 || amenity.condition < 3000 ||
          amenity.capacity <= 0)
        continue;
      const int quality =
          std::clamp((amenity.cleanliness + amenity.condition) / 200, 0, 100);
      const int capacityScore = std::clamp(amenity.capacity * 10, 0, 100);
      const int attractiveness =
          std::clamp((quality * 80 + capacityScore * 20) / 100, 1, 100);
      switch (amenity.type) {
      case AmenityType::Gym:
        bookingContext.hasGym = true;
        bookingContext.gymScore =
            std::max(bookingContext.gymScore, attractiveness);
        break;
      case AmenityType::Spa:
        bookingContext.hasSpa = true;
        bookingContext.spaScore =
            std::max(bookingContext.spaScore, attractiveness);
        break;
      case AmenityType::Pool:
        bookingContext.hasPool = true;
        bookingContext.poolScore =
            std::max(bookingContext.poolScore, attractiveness);
        break;
      }
    }

    const std::int64_t arrivalStart =
        static_cast<std::int64_t>(arrivalDay) * 86400;
    const std::int64_t arrivalEnd = arrivalStart + 86400;
    for (const auto &booking : events.snapshot().bookings)
      if (booking.phase != EventPhase::Cancelled &&
          booking.startSecond < arrivalEnd && booking.endSecond > arrivalStart)
        bookingContext.eventAttendees = std::min(
            500, bookingContext.eventAttendees + std::max(0, booking.attendees));

    const double reputationUtility =
        0.2 + 0.8 * std::clamp((economy.reputation - 60.0) / 20.0, 0.0, 1.0);
    for (Room *r : free) {
      const std::uint64_t bookingOrdinal =
          static_cast<std::uint64_t>(
              reservations.size() + completedReservationHistory.size()) +
          1u;
      std::mt19937_64 profileRandom(
          mixedSeed(seed, bookingOrdinal, 0, 0, 0x4755455354ULL));
      auto roomContext = bookingContext;
      roomContext.roomRateCents = r->nightlyRateCents;
      const GuestProfileView prospectiveProfile =
          generateGuestProfile(profileRandom, roomContext);
      const auto archetypeIndex =
          static_cast<std::size_t>(prospectiveProfile.archetype);
      const int captureBasisPoints =
          archetypeIndex <
                  guestDemandEnvironment.archetypeMarketCaptureBasisPoints.size()
              ? guestDemandEnvironment
                    .archetypeMarketCaptureBasisPoints[archetypeIndex]
              : 10000;
      const double marketCapture =
          static_cast<double>(captureBasisPoints) / 10000.0;

      const double priceRatio = r->nightlyRateCents / 16000.0;
      double priceUtility = 0;
      if (priceRatio <= 0.75)
        priceUtility = 1;
      else if (priceRatio <= 1.0)
        priceUtility = 1.0 - (priceRatio - 0.75) * 0.8;
      else if (priceRatio <= 1.25)
        priceUtility = 0.8 - (priceRatio - 1.0) * 2.2;
      else if (priceRatio <= 1.5)
        priceUtility = 0.25 - (priceRatio - 1.25);
      const double dailyChance = std::clamp(
          baseDemand * reputationUtility * priceUtility * marketCapture,
          0.0, 1.0);
      const double hourlyChance =
          dailyChance >= 1.0 ? 1.0
                             : 1.0 - std::pow(1.0 - dailyChance, 1.0 / 24.0);
      std::mt19937_64 conversionRandom(
          mixedSeed(seed, static_cast<std::uint64_t>(r->id),
                    static_cast<std::uint64_t>(day),
                    static_cast<std::uint64_t>(hour), 0x434f4e56455254ULL));
      if (std::generate_canonical<double, 32>(conversionRandom) > hourlyChance)
        continue;

      Reservation z;
      z.id = nextId++;
      z.profile = prospectiveProfile;
      z.guestName = "Guest " + std::to_string(z.id);
      z.partySize = detail::partySizeFor(
          z.profile.archetype,
          mixedSeed(seed, bookingOrdinal, 0, 0, 0x5041525459ULL),
          r->capacity);
      z.roomId = r->id;
      z.arrivalDay = arrivalDay;
      const std::uint64_t stayRandom =
          mixedSeed(seed, bookingOrdinal, 0, 0, 0x535441594e494748ULL);
      z.departureDay =
          z.arrivalDay + detail::stayNightsFor(z.profile, stayRandom);
      z.nightlyRateCents = r->nightlyRateCents;
      z.nightlyRate = z.nightlyRateCents / 100.0;
      reservations.push_back(z);
      reservationIndex[z.id] = reservations.size() - 1;
      r->status = RoomStatus::Reserved;
      r->reservationId = z.id;
    }
  }
  void arrivals(int day) {
    if (!has(TileKind::FrontDesk))
      return;
    for (auto &z : reservations)
      if (!z.arrived && !z.completed && z.arrivalDay <= day) {
        auto *r = getRoom(z.roomId);
        if (!r || r->status == RoomStatus::OutOfOrder)
          continue;
        z.arrived = true;
        for (int member = 0; member < z.partySize; ++member) {
        Person p;
        p.id = nextId++;
        p.partyIndex = member;
        p.name = member == 0 ? z.guestName
                             : z.guestName + " (" + std::to_string(member + 1) +
                                   " of " + std::to_string(z.partySize) + ")";
        p.kind = PersonKind::Guest;
        p.position = entrance();
        p.destination = frontDesk();
        p.state = PersonState::Traveling;
        p.satisfaction = z.satisfaction;
        p.hunger = 90;
        p.rest = 90;
        p.profile = z.profile;
        p.queueToleranceSeconds = queueToleranceFor(z.profile);
        p.patience = std::clamp(z.profile.patience * 100.0, 0.0, 100.0);
        p.goal = "Reach front desk";
        p.reservation = z.id;
        p.reservationId = z.id;
        people.push_back(p);
        personIndex[p.id] = people.size() - 1;
        }
      }
  }
  // A room somebody has slept in goes back to housekeeping, or to engineering
  // when it is no longer fit to sell.
  void releaseUsedRoom(Room &room) {
    room.cleanliness = 25;
    room.reservationId = 0;
    if (room.condition < 35) {
      if (!createRoomTask(TaskKind::Repair, room.id, room.door, repairWork))
        throw std::logic_error(
            "failed to mirror checkout repair into FINAL-04");
      room.status = RoomStatus::OutOfOrder;
    } else {
      if (!createRoomTask(TaskKind::Turnover, room.id, room.door, turnoverWork))
        throw std::logic_error(
            "failed to mirror checkout turnover into FINAL-04");
      room.status = RoomStatus::VacantDirty;
    }
  }
  Person *partyLeader(EntityId reservationId) {
    for (auto &person : people)
      if (person.kind == PersonKind::Guest && person.partyIndex == 0 &&
          person.reservation == reservationId)
        return &person;
    return nullptr;
  }
  const Person *partyLeader(EntityId reservationId) const {
    return const_cast<Impl *>(this)->partyLeader(reservationId);
  }
  void sendParty(EntityId reservationId, Position destination,
                 std::string_view goal) {
    for (auto &person : people)
      if (person.kind == PersonKind::Guest &&
          person.reservation == reservationId) {
        person.destination = destination;
        person.state = PersonState::Traveling;
        person.goal = goal;
      }
  }
  [[nodiscard]] GuestPsychologySnapshot
  psychologyOf(const Reservation &reservation) const {
    return detail::liveGuestPsychology(reservation,
                                       partyLeader(reservation.id), elapsed);
  }
  // Stores a changed state of mind and moves the stay's running satisfaction by
  // the same amount, so reviews and reputation follow what actually happened.
  void storePsychology(Reservation &reservation, int overallBefore,
                       const GuestPsychologySnapshot &after) {
    reservation.psychologyArchive = detail::serializeGuestPsychology(after);
    const double change = after.satisfaction.overall - overallBefore;
    reservation.satisfaction =
        std::clamp(reservation.satisfaction + change, 0.0, 100.0);
    for (auto &person : people)
      if (person.kind == PersonKind::Guest &&
          person.reservation == reservation.id)
        person.satisfaction = reservation.satisfaction;
  }
  void recordStayEvent(Reservation &reservation, ExperienceEvent event) {
    event.timestampSeconds = elapsed;
    event.locationId = reservation.roomId;
    const auto before = psychologyOf(reservation);
    GuestPsychology service(seed);
    service.restoreGuest(before);
    service.recordExperience(reservation.id, event);
    storePsychology(reservation, before.satisfaction.overall,
                    *service.snapshot(reservation.id));
  }
  void rememberLongQueue(Reservation &reservation, const Person &leader,
                         int toleranceSeconds) {
    ExperienceEvent queue;
    queue.type = ExperienceEventType::LongCheckInQueue;
    queue.category = ExperienceCategory::ArrivalDeparture;
    queue.observedValue = leader.queueWaitSeconds;
    queue.expectedValue = toleranceSeconds;
    queue.rawImpact = -50;
    queue.complaintEligible = true;
    recordStayEvent(reservation, queue);
  }
  void recordCheckInExperience(Reservation &reservation, const Person &leader,
                               const Room &room) {
    const double waitMinutes = leader.queueWaitSeconds / 60.0;
    const double toleranceMinutes = leader.queueToleranceSeconds / 60.0;
    ExperienceEvent arrival;
    arrival.category = ExperienceCategory::ArrivalDeparture;
    arrival.observedValue = leader.queueWaitSeconds;
    if (waitMinutes <= 5.0) {
      arrival.type = ExperienceEventType::FastCheckIn;
      arrival.expectedValue = 300;
      arrival.rawImpact = static_cast<int>(
          std::clamp(std::lround((5.0 - waitMinutes) * 2.0), 1L, 10L));
      recordStayEvent(reservation, arrival);
    } else if (waitMinutes > toleranceMinutes &&
               !detail::remembers(psychologyOf(reservation),
                                  ExperienceEventType::LongCheckInQueue)) {
      arrival.type = ExperienceEventType::LongCheckInQueue;
      arrival.expectedValue = leader.queueToleranceSeconds;
      arrival.rawImpact = -static_cast<int>(std::clamp(
          std::lround((waitMinutes - toleranceMinutes) * 2.0), 1L, 45L));
      arrival.complaintEligible = true;
      recordStayEvent(reservation, arrival);
    }

    const int cleanliness = static_cast<int>(std::lround(room.cleanliness));
    if (cleanliness >= 85 || cleanliness < 60) {
      ExperienceEvent clean;
      clean.category = ExperienceCategory::Cleanliness;
      clean.observedValue = cleanliness;
      clean.expectedValue = 70;
      clean.type = cleanliness >= 85
                       ? ExperienceEventType::ExcellentRoomCleanliness
                       : ExperienceEventType::DirtyBathroom;
      clean.rawImpact =
          cleanliness >= 85
              ? std::clamp((cleanliness - 70) * 2 / 5, 1, 12)
              : -std::clamp(70 - cleanliness, 10, 50);
      clean.complaintEligible = cleanliness < 60;
      recordStayEvent(reservation, clean);
    }
    const int condition = static_cast<int>(std::lround(room.condition));
    if (condition < 50) {
      ExperienceEvent worn;
      worn.type = ExperienceEventType::BrokenAC;
      worn.category = ExperienceCategory::Room;
      worn.observedValue = condition;
      worn.expectedValue = 70;
      worn.rawImpact = -std::clamp(70 - condition, 10, 50);
      worn.memoryHalfLifeHours = 72;
      worn.complaintEligible = true;
      recordStayEvent(reservation, worn);
    }
  }
  // How loud current building and repair work is at a room, 0 when out of
  // earshot. Work carries eight tiles on its own floor.
  [[nodiscard]] int workNoiseAt(const Room &room) const {
    int loudest = 0;
    for (const auto &task : tasks)
      if (task.status == TaskStatus::Working &&
          (task.kind == TaskKind::Build || task.kind == TaskKind::Repair) &&
          task.target.floor == room.door.floor) {
        const int distance = manhattan(task.target, room.door);
        if (distance <= 8)
          loudest = std::max(loudest, 45 - distance * 5);
      }
    return loudest;
  }
  void disturbSleepers(int day, int hour) {
    const int night = hour >= 22 ? day : day - 1;
    for (auto &reservation : reservations) {
      if (!reservation.checkedIn || reservation.checkoutStarted ||
          reservation.lastNoiseNight == night)
        continue;
      const auto *room = getRoom(reservation.roomId);
      const auto *leader = partyLeader(reservation.id);
      if (!room || !leader || leader->state != PersonState::Sleeping)
        continue;
      const int loudness = workNoiseAt(*room);
      if (loudness == 0)
        continue;
      const auto traits = reservation.profile.traitFlags;
      double sensitivity = 0.5 + reservation.profile.noiseSensitivity;
      if (traits & guestTraitFlag(GuestTrait::LightSleeper))
        sensitivity *= 1.5;
      if (traits & guestTraitFlag(GuestTrait::HeavySleeper))
        sensitivity *= 0.5;
      ExperienceEvent noise;
      noise.type = ExperienceEventType::NoiseDisturbance;
      noise.category = ExperienceCategory::Quiet;
      noise.observedValue = loudness;
      noise.rawImpact = -std::clamp(
          static_cast<int>(std::lround(loudness * sensitivity)), 5, 50);
      noise.complaintEligible = true;
      reservation.lastNoiseNight = night;
      recordStayEvent(reservation, noise);
      for (auto &person : people)
        if (person.kind == PersonKind::Guest &&
            person.reservation == reservation.id)
          person.rest = std::max(0.0, person.rest - 10.0);
    }
  }
  [[nodiscard]] bool causeFixed(const Reservation &reservation,
                                const Complaint &complaint) const {
    const auto found = roomIndex.find(reservation.roomId);
    const Room *room =
        found == roomIndex.end() ? nullptr : &rooms[found->second];
    switch (complaint.sourceEvent) {
    case ExperienceEventType::LongCheckInQueue:
    case ExperienceEventType::RoomNotReady:
      return reservation.checkedIn;
    case ExperienceEventType::DirtyBathroom:
      return room && (room->id != complaint.locationId ||
                      room->cleanliness >= 70);
    case ExperienceEventType::BrokenAC:
      return room &&
             (room->id != complaint.locationId || room->condition >= 60);
    case ExperienceEventType::NoiseDisturbance:
      return room && workNoiseAt(*room) == 0;
    default:
      return true;
    }
  }
  [[nodiscard]] bool barOpen() const {
    const int minuteOfDay = static_cast<int>((elapsed / 60) % 1440);
    for (const auto &venue : food.snapshot(false).venues)
      if (venue.channel == FoodOrderChannel::Bar && venue.enabled &&
          (venue.openMinuteOfDay == venue.closeMinuteOfDay ||
           (venue.openMinuteOfDay < venue.closeMinuteOfDay
                ? minuteOfDay >= venue.openMinuteOfDay &&
                      minuteOfDay < venue.closeMinuteOfDay
                : minuteOfDay >= venue.openMinuteOfDay ||
                      minuteOfDay < venue.closeMinuteOfDay)))
        return true;
    return false;
  }
  // The next step up: the cheapest ready room that costs more than this one.
  [[nodiscard]] const Room *upgradeFor(const Reservation &reservation) const {
    if (!reservation.checkedIn || reservation.checkoutStarted)
      return nullptr;
    const auto current = roomIndex.find(reservation.roomId);
    if (current == roomIndex.end())
      return nullptr;
    const auto currentRate = rooms[current->second].nightlyRateCents;
    const Room *best = nullptr;
    for (const auto &room : rooms)
      if (room.status == RoomStatus::VacantReady && !room.closed &&
          room.reachable && room.reservationId == 0 &&
          room.nightlyRateCents > currentRate &&
          room.capacity >= reservation.partySize &&
          (!best || room.nightlyRateCents < best->nightlyRateCents ||
           (room.nightlyRateCents == best->nightlyRateCents &&
            room.id < best->id)))
        best = &room;
    return best;
  }
  [[nodiscard]] std::int64_t
  recoveryCostCents(const Reservation &reservation,
                    GuestRecoveryOption option) const {
    const std::int64_t stayCents =
        reservation.nightlyRateCents *
        (reservation.departureDay - reservation.arrivalDay);
    std::int64_t cost = 0;
    if (option == GuestRecoveryOption::FreeDrink)
      cost = freeDrinkCostCents;
    else if (option == GuestRecoveryOption::PartialRoomRefund)
      cost = reservation.nightlyRateCents / 2;
    else if (option == GuestRecoveryOption::FullNightRefund)
      cost = reservation.nightlyRateCents;
    return std::clamp<std::int64_t>(stayCents - reservation.compensationCents,
                                    0, cost);
  }
  struct RecoveryPlan {
    const Reservation *reservation{};
    GuestPsychologySnapshot psychology;
    GuestRecoveryOutcome outcome;
    std::int64_t costCents{};
  };
  [[nodiscard]] RecoveryPlan planRecovery(EntityId guestId,
                                          std::size_t complaintIndex,
                                          GuestRecoveryOption option) const {
    RecoveryPlan plan;
    const auto found = reservationIndex.find(guestId);
    if (found == reservationIndex.end() ||
        !reservations[found->second].arrived ||
        reservations[found->second].completed) {
      plan.outcome.unavailableReason = "This guest is not in the hotel";
      return plan;
    }
    const auto &reservation = reservations[found->second];
    plan.reservation = &reservation;
    plan.psychology = psychologyOf(reservation);
    if (complaintIndex >= plan.psychology.complaints.size()) {
      plan.outcome.unavailableReason = "Complaint not found";
      return plan;
    }
    const auto &complaint = plan.psychology.complaints[complaintIndex];
    GuestRecoveryContext context;
    for (const auto &person : people)
      if (person.kind == PersonKind::Receptionist && person.onShift &&
          !person.absent)
        context.staffHospitality =
            std::max(context.staffHospitality,
                     std::clamp(person.skill / 100.0, 0.0, 1.0));
    const auto traits = reservation.profile.traitFlags;
    if (traits & guestTraitFlag(GuestTrait::Forgiving))
      context.guestForgiveness = 1.0;
    else if (traits & guestTraitFlag(GuestTrait::ComplaintProne))
      context.guestForgiveness = 0.6;
    context.responseMinutes =
        std::max<std::int64_t>(0, elapsed - complaint.timestampSeconds) / 60.0;
    context.causeFixed = causeFixed(reservation, complaint);
    context.barOpen = barOpen();
    context.upgradeAvailable = upgradeFor(reservation) != nullptr;
    plan.outcome = calculateGuestRecovery(complaint, option, context);
    plan.costCents = recoveryCostCents(reservation, option);
    if (plan.outcome && plan.costCents == 0 &&
        option != GuestRecoveryOption::ApologyOnly &&
        option != GuestRecoveryOption::RoomUpgrade)
      plan.outcome = {0, "This stay is already fully refunded"};
    return plan;
  }
  void finalizeReview(const Reservation &reservation) {
    // The review being written is almost always the newest one.
    for (auto it = reviews.rbegin(); it != reviews.rend(); ++it)
      if (auto &review = *it; review.reservationId == reservation.id) {
        const auto draft = buildGuestReview(
            psychologyOf(reservation), seed,
            static_cast<std::int64_t>(review.day) * 86400 + 12 * 3600);
        review.score = draft.score;
        review.text = draft.text;
        return;
      }
  }
  void beginDepartures(int day) {
    if (!has(TileKind::FrontDesk))
      return;
    for (auto &z : reservations)
      if (z.checkedIn && !z.checkoutStarted && !z.completed &&
          z.departureDay <= day) {
        auto *r = getRoom(z.roomId);
        z.checkoutStarted = true;
        z.checkoutCleanliness = r ? r->cleanliness : 80;
        if (r)
          releaseUsedRoom(*r);
        sendParty(z.id, frontDesk(), "Reach front desk for checkout");
      }
  }
  void walkRelocateGuest(Person &guest) {
    auto *reservation = getReservation(guest.reservation);
    if (!reservation || reservation->checkedIn || reservation->completed ||
        reservation->walkedRelocated)
      return;

    reservation->checkInTravelSeconds = guest.travelSeconds;
    reservation->checkInWaitSeconds = guest.queueWaitSeconds;
    reservation->satisfaction = guest.satisfaction;

    GuestPsychology psychology(seed);
    bool queueRemembered = false;
    if (!reservation->psychologyArchive.empty()) {
      const auto stored =
          detail::deserializeGuestPsychology(reservation->psychologyArchive);
      queueRemembered = detail::remembers(
          stored, ExperienceEventType::LongCheckInQueue);
      psychology.restoreGuest(stored);
    } else
      psychology.initializeGuest(reservation->id, reservation->profile);
    ExperienceEvent abandonment;
    abandonment.type = ExperienceEventType::LongCheckInQueue;
    abandonment.timestampSeconds = elapsed;
    abandonment.locationId = reservation->roomId;
    abandonment.category = ExperienceCategory::ArrivalDeparture;
    abandonment.observedValue = guest.queueWaitSeconds;
    abandonment.expectedValue =
        guest.queueToleranceSeconds > 0 ? guest.queueToleranceSeconds : 8 * 60;
    abandonment.rawImpact = -50;
    abandonment.memorySalience = 10000;
    abandonment.memoryHalfLifeHours = 24;
    abandonment.complaintEligible = true;
    if (!queueRemembered)
      psychology.recordExperience(reservation->id, abandonment);
    reservation->psychologyArchive =
        detail::serializeGuestPsychology(*psychology.snapshot(reservation->id));

    reservation->walkedRelocated = true;
    reservation->completed = true;

    if (auto *room = getRoom(reservation->roomId);
        room && room->reservationId == reservation->id) {
      room->reservationId = 0;
      if (!room->closed && room->status != RoomStatus::OutOfOrder)
        room->status = RoomStatus::VacantReady;
    }

    for (auto &task : tasks) {
      if (task.kind != TaskKind::CheckIn || task.targetId != guest.id ||
          task.status == TaskStatus::Completed)
        continue;
      if (task.employeeId != 0) {
        if (auto *employee = getPerson(task.employeeId);
            employee && employee->task == task.id) {
          employee->task = 0;
          if (employee->kind != PersonKind::Guest && employee->onShift)
            employee->state = PersonState::Idle;
        }
      }
      task.employeeId = 0;
      task.workRemainingSeconds = 0;
      task.blockedReason.clear();
      task.status = TaskStatus::Completed;
    }

    for (auto &member : people)
      if (member.kind == PersonKind::Guest &&
          member.reservation == reservation->id) {
        member.task = 0;
        member.state = PersonState::CheckedOut;
        member.goal = "Walked / relocated";
      }
  }

  void completeCheckout(Person &guest) {
    auto *z = getReservation(guest.reservation);
    if (!z || z->completed)
      return;
    auto *r = getRoom(z->roomId);
    z->completed = true;
    economy.completedStays++;
    const auto charge = z->nightlyRateCents * (z->departureDay - z->arrivalDay);
    economy.revenueCents += charge;
    economy.cashCents += charge;
    const int score =
        static_cast<int>(std::clamp(z->satisfaction + z->checkoutCleanliness -
                                        80 - ((r && !r->reachable) ? 20 : 0),
                                    0.0, 100.0));
    reviews.push_back({z->id, simulationDay(elapsed),
                       static_cast<double>(score), {}});
    finalizeReview(*z);
    const double reputationWeight =
        z->profile.archetype == GuestArchetype::CriticReviewer
            ? criticReviewReputationWeight
            : normalReviewReputationWeight;
    economy.reputation =
        economy.reputation * (1.0 - reputationWeight) + score * reputationWeight;
    sendParty(z->id, entrance(), "Leave hotel");
  }
  bool shiftActive(const Person &p, int hour) const {
    if (p.shiftStartHour == p.shiftEndHour)
      return true;
    if (p.shiftStartHour < p.shiftEndHour)
      return hour >= p.shiftStartHour && hour < p.shiftEndHour;
    return hour >= p.shiftStartHour || hour < p.shiftEndHour;
  }
  std::int64_t shiftInstanceKey(const Person &p, int day, int hour) const {
    if (p.shiftStartHour == p.shiftEndHour)
      return static_cast<std::int64_t>(day) * 24 + p.shiftStartHour;
    int startDay = day;
    if (p.shiftStartHour > p.shiftEndHour && hour < p.shiftEndHour)
      --startDay;
    return static_cast<std::int64_t>(startDay) * 24 + p.shiftStartHour;
  }
  bool eligible(const Person &p, const Task &task) const {
    if (task.kind == TaskKind::Break || task.kind == TaskKind::Training)
      return p.id == task.targetId;
    if (task.kind == TaskKind::Turnover || task.kind == TaskKind::Restock)
      return p.kind == PersonKind::Housekeeper;
    if (task.kind == TaskKind::Repair || task.kind == TaskKind::Build)
      return p.kind == PersonKind::Maintenance;
    return p.kind == PersonKind::Receptionist;
  }
  void postAccruedWage(Person &person) {
    const std::int64_t cents = person.accruedWageUnits / 3600;
    person.accruedWageUnits %= 3600;
    economy.payrollCents += cents;
    economy.cashCents -= cents;
  }
  void staffAndTasks() {
    const int hour = static_cast<int>((elapsed / 3600) % 24);
    const int day = simulationDay(elapsed);
    std::vector<EntityId> failedRooms;

    for (auto &p : people) {
      if (p.kind == PersonKind::Guest)
        continue;

      const bool scheduled = shiftActive(p, hour);
      if (scheduled) {
        const auto key = shiftInstanceKey(p, day, hour);
        if (p.shiftInstanceKey != key) {
          for (auto &task : tasks)
            if (task.kind == TaskKind::Break && task.targetId == p.id &&
                task.status != TaskStatus::Completed) {
              task.employeeId = 0;
              task.status = TaskStatus::Completed;
            }
          p.shiftInstanceKey = key;
          p.shiftWorkedSeconds = 0;
          p.breakMinutesTakenToday = 0;
          p.breakTaskCreated = false;
          p.onBreak = false;
          p.inTraining = false;
          p.absent = Workforce::absentForShift(seed, p.id, key, p.reliability);
        }

        p.onShift = !p.absent;
        if (!p.onShift) {
          p.state = PersonState::OffDuty;
          p.onBreak = false;
          p.inTraining = false;
          p.task = 0;
          continue;
        }

        p.accruedWageUnits += p.hourlyWageCents;
        if (p.state == PersonState::OffDuty)
          p.state = PersonState::Idle;
        if (!p.onBreak && !p.inTraining)
          ++p.shiftWorkedSeconds;

        const int breakDueSeconds = staffBreakAfterMinutes * 60;
        if (staffBreakAfterMinutes > 0 &&
            p.shiftWorkedSeconds >= breakDueSeconds &&
            p.breakMinutesTakenToday == 0 && !p.breakTaskCreated) {
          Task task;
          task.id = nextId++;
          task.kind = TaskKind::Break;
          task.targetId = p.id;
          task.target = p.position;
          task.total = task.workRemainingSeconds =
              static_cast<double>(staffBreakDurationMinutes * 60);
          task.notBeforeSecond = elapsed;
          tasks.push_back(task);
          p.breakTaskCreated = true;
        }
        if (staffBreakAfterMinutes > 0 &&
            p.shiftWorkedSeconds > breakDueSeconds &&
            p.breakMinutesTakenToday == 0 && !p.onBreak) {
          p.fatigue = std::min(
              100.0, p.fatigue + missedBreakFatiguePerHour / 3600.0);
          p.morale = std::max(
              0.0, p.morale - missedBreakMoralePerHour / 3600.0);
        }
      } else {
        p.onShift = false;
        p.absent = false;
        p.onBreak = false;
        p.inTraining = false;
        p.state = PersonState::OffDuty;
        p.fatigue = std::max(0.0, p.fatigue - 12.0 / 3600.0);
        p.task = 0;
      }
    }

    auto assignReady = [&](int priority) {
      for (auto &task : tasks) {
        const int taskPriority = task.kind == TaskKind::Break
                                     ? 0
                                     : task.kind == TaskKind::Training ? 1 : 2;
        if (taskPriority != priority || elapsed < task.notBeforeSecond ||
            (task.status != TaskStatus::Ready &&
             task.status != TaskStatus::Blocked))
          continue;

        if (task.kind == TaskKind::Break) {
          auto *owner = getPerson(task.targetId);
          if (!owner || !owner->onShift || owner->absent) {
            if (owner)
              owner->breakTaskCreated = false;
            task.employeeId = 0;
            task.status = TaskStatus::Completed;
            continue;
          }
          task.target = owner->position;
        } else if (task.kind == TaskKind::Training) {
          auto *owner = getPerson(task.targetId);
          if (!owner || !owner->onShift || owner->absent)
            continue;
          task.target = owner->position;
        }

        bool resources = true;
        if (task.kind == TaskKind::Turnover)
          resources =
              task.resourcesClaimed ||
              (has(TileKind::SupplyCloset) &&
               services.canClaimRoomTurnSuppliesForSimulation(task.targetId));
        if (task.kind == TaskKind::Repair)
          resources =
              task.resourcesClaimed ||
              services.canClaimCorrectivePartForSimulation(task.targetId);
        if (task.kind == TaskKind::CheckIn || task.kind == TaskKind::CheckOut)
          resources = has(TileKind::FrontDesk);
        if (!resources) {
          task.status = TaskStatus::Blocked;
          task.blockedReason = "Required local supplies unavailable";
          continue;
        }

        task.blockedReason.clear();
        task.status = TaskStatus::Ready;
        Person *best = nullptr;
        int bestDistance = std::numeric_limits<int>::max();
        for (auto &p : people)
          if (p.onShift && !p.absent && p.task == 0 &&
              p.goal != "Preventive maintenance" && eligible(p, task)) {
            const int distance = manhattan(p.position, task.target);
            if (distance < bestDistance ||
                (distance == bestDistance && (!best || p.id < best->id))) {
              bestDistance = distance;
              best = &p;
            }
          }
        if (!best)
          continue;

        if (task.kind == TaskKind::Repair && !task.resourcesClaimed) {
          if (!services.claimCorrectivePartForSimulation(task.targetId)) {
            task.status = TaskStatus::Blocked;
            task.blockedReason = "Canonical maintenance part unavailable";
            continue;
          }
          task.resourcesClaimed = true;
        }

        task.employeeId = best->id;
        best->task = task.id;
        best->destination =
            (task.kind == TaskKind::Turnover && !task.resourcesClaimed)
                ? supply()
                : task.target;
        best->state = PersonState::Traveling;
        task.status = TaskStatus::Traveling;
        if (task.kind == TaskKind::Turnover)
          if (auto *room = getRoom(task.targetId))
            room->status = RoomStatus::Cleaning;
      }
    };

    assignReady(0);
    assignReady(1);
    assignReady(2);

    for (auto &task : tasks) {
      if (!task.employeeId || task.status == TaskStatus::Completed ||
          task.status == TaskStatus::Blocked)
        continue;
      auto *p = getPerson(task.employeeId);
      if (!p || !p->onShift || p->absent) {
        if (p) {
          p->task = 0;
          p->onBreak = false;
          p->inTraining = false;
          p->state = PersonState::OffDuty;
        }
        task.employeeId = 0;
        if (task.kind == TaskKind::Break) {
          task.status = TaskStatus::Completed;
          if (p)
            p->breakTaskCreated = false;
        } else {
          task.status = TaskStatus::Ready;
        }
        continue;
      }

      if (p->state == PersonState::Traveling) {
        if (task.kind != TaskKind::Break && task.kind != TaskKind::Training) {
          p->fatigue = std::min(100.0, p->fatigue + 4.0 / 3600.0);
          ++p->travelSeconds;
        }
        const auto next = nextPathStep(*p);
        if (!next && !same(p->position, p->destination)) {
          task.status = TaskStatus::Ready;
          task.employeeId = 0;
          p->task = 0;
          p->state = PersonState::Idle;
          continue;
        }
        if (next)
          p->position = *next;
        if (same(p->position, p->destination)) {
          if (task.kind == TaskKind::Turnover &&
              same(p->destination, supply()) && !task.resourcesClaimed) {
            if (!services.claimRoomTurnSuppliesForSimulation(task.targetId)) {
              task.status = TaskStatus::Blocked;
              task.blockedReason = "Canonical room supplies unavailable";
              task.employeeId = 0;
              p->task = 0;
              p->state = PersonState::Idle;
              continue;
            }
            task.resourcesClaimed = true;
            p->destination = task.target;
            p->state = PersonState::Traveling;
          } else {
            p->state = PersonState::Working;
            task.status = TaskStatus::Working;
            markBuildStarted(task);
          }
        }
        continue;
      }

      if (p->state != PersonState::Working)
        continue;

      if (task.kind == TaskKind::Break) {
        p->onBreak = true;
        p->inTraining = false;
        p->fatigue = std::max(0.0, p->fatigue - 12.0 / 3600.0);
        task.workRemainingSeconds -= 1.0;
      } else if (task.kind == TaskKind::Training) {
        p->onBreak = false;
        p->inTraining = true;
        task.workRemainingSeconds -= 1.0;
        p->trainingProgress =
            task.total > 0
                ? std::clamp(
                      100.0 * (1.0 - task.workRemainingSeconds / task.total),
                      0.0, 100.0)
                : 100.0;
      } else {
        p->onBreak = false;
        p->inTraining = false;
        const double fatiguePerHour =
            task.kind == TaskKind::Turnover
                ? 10.0
                : task.kind == TaskKind::Build
                      ? 8.0
                      : (task.kind == TaskKind::CheckIn ||
                                 task.kind == TaskKind::CheckOut
                             ? 4.0
                             : 6.0);
        p->fatigue =
            std::min(100.0, p->fatigue + fatiguePerHour / 3600.0);
        double efficiency = 0.75 + 0.75 * p->skill / 100.0;
        if (p->fatigue > 80)
          efficiency /= 1.25;
        else if (p->fatigue > 60)
          efficiency /= 1.10;
        task.workRemainingSeconds -= efficiency;
      }

      if (task.workRemainingSeconds > 0)
        continue;

      task.status = TaskStatus::Completed;
      p->task = 0;
      p->state = PersonState::Idle;
      if (task.kind == TaskKind::Break) {
        p->onBreak = false;
        p->breakTaskCreated = false;
        p->breakMinutesTakenToday +=
            static_cast<int>(std::ceil(task.total / 60.0));
        continue;
      }
      if (task.kind == TaskKind::Training) {
        p->inTraining = false;
        p->trainingProgress = 100.0;
        p->skill =
            std::clamp(p->skill + task.trainingSkillGain, 0.0, 100.0);
        continue;
      }
      if (task.kind == TaskKind::CheckIn) {
        if (auto *guest = getPerson(task.targetId)) {
          for (auto &reservation : reservations)
            if (reservation.id == guest->reservation) {
              if (auto *room = getRoom(reservation.roomId)) {
                recordCheckInExperience(reservation, *guest, *room);
                sendParty(reservation.id, room->door, "Reach assigned room");
                reservation.checkedIn = true;
                room->status = RoomStatus::Occupied;
              }
            }
        }
      }
      if (task.kind == TaskKind::CheckOut)
        if (auto *guest = getPerson(task.targetId))
          completeCheckout(*guest);
      if (task.kind == TaskKind::Build)
        completeBuildJob(task);

      if (auto *room = getRoom(task.targetId)) {
        if (task.kind == TaskKind::Turnover && !room->closed) {
          if (room->condition < 35) {
            room->status = RoomStatus::OutOfOrder;
            failedRooms.push_back(room->id);
          } else {
            // Physical labor is complete; FINAL-04 service completion remains
            // authoritative for final sellability.
            room->status = RoomStatus::Cleaning;
            room->cleanliness = std::clamp(
                70 + p->skill * 0.3 - p->fatigue * 0.1, 0.0, 100.0);
          }
        }
        if (task.kind == TaskKind::Repair) {
          // Physical completion does not reset condition. FINAL-04
          // engineering owns the repair state and condition reset.
          if (!room->closed)
            room->status = RoomStatus::OutOfOrder;
        }
      }
    }

    for (EntityId roomId : failedRooms)
      if (auto *room = getRoom(roomId))
        if (!createRoomTask(TaskKind::Repair, roomId, room->door, repairWork))
          throw std::logic_error(
              "failed to mirror turnover failure repair into FINAL-04");

    // Supply labor to authoritative FINAL-04 preventive engineering work
    // without creating a second physical task authority. The service runtime
    // remains the only owner of work-order progress.
    preventiveManagedEngineeringScratch.clear();
    preventiveWorkingEngineeringScratch.clear();
    for (auto &person : people)
      if (person.goal == "Preventive maintenance" && person.task == 0) {
        person.goal.clear();
        person.state = person.onShift ? PersonState::Idle : PersonState::OffDuty;
      }
    std::unordered_set<EntityId> preventiveWorkers;
    const auto engineering = services.engineering().snapshot();
    for (const auto &order : engineering.workOrders) {
      if (order.type != WorkOrderType::Preventive ||
          order.stage == WorkOrderStage::Completed)
        continue;
      auto *target = getRoom(order.assetId);
      if (!target)
        continue;
      // Simulation owns this work order whether or not a technician is
      // currently available. Keeping it in the managed set prevents FINAL-04
      // standalone progression from bypassing physical labor.
      preventiveManagedEngineeringScratch.push_back(order.assetId);
      Person *best = nullptr;
      int bestDistance = std::numeric_limits<int>::max();
      for (auto &person : people) {
        if (person.kind != PersonKind::Maintenance || !person.onShift ||
            person.absent || person.task != 0 ||
            preventiveWorkers.contains(person.id))
          continue;
        const int distance = manhattan(person.position, target->door);
        if (distance < bestDistance ||
            (distance == bestDistance && (!best || person.id < best->id))) {
          bestDistance = distance;
          best = &person;
        }
      }
      if (!best)
        continue;
      preventiveWorkers.insert(best->id);
      best->destination = target->door;
      best->goal = "Preventive maintenance";
      if (!same(best->position, best->destination)) {
        auto route = path(best->position, best->destination);
        if (route.empty()) {
          best->state = PersonState::Idle;
          best->goal.clear();
          continue;
        }
        best->state = PersonState::Traveling;
        best->position = route.front();
        ++best->travelSeconds;
        best->fatigue = std::min(100.0, best->fatigue + 4.0 / 3600.0);
        continue;
      }
      preventiveWorkingEngineeringScratch.push_back(order.assetId);
      best->state = PersonState::Working;
      best->fatigue = std::min(100.0, best->fatigue + 6.0 / 3600.0);
    }
  }
  void guests() {
    const int hour = static_cast<int>((elapsed / 3600) % 24);
    for (auto &p : people)
      if (p.kind == PersonKind::Guest && p.state != PersonState::CheckedOut) {
        if (p.state == PersonState::Sleeping && hour >= 7 && hour < 22) {
          p.state = PersonState::Idle;
          p.goal = "Relax in room";
        } else if (p.state == PersonState::Idle && (hour >= 22 || hour < 7)) {
          p.state = PersonState::Sleeping;
          p.goal = "Sleep in room";
        }
        if (p.state == PersonState::Sleeping)
          p.rest = std::min(100.0, p.rest + 22.0 / 3600.0);
        else {
          p.hunger = std::max(0.0, p.hunger - hungerRate / 60.0);
          p.rest = std::max(0.0, p.rest - restLoss / 60.0);
        }
        if (p.state == PersonState::Traveling) {
          ++p.travelSeconds;
          const auto next = nextPathStep(p);
          if (next)
            p.position = *next;
          else {
            p.queueWaitSeconds += 1;
            p.patience = std::max(0.0, p.patience - 1.0 / 120);
            if (p.queueWaitSeconds >
                (p.queueToleranceSeconds > 0 ? p.queueToleranceSeconds : 8 * 60))
              p.satisfaction = std::max(0.0, p.satisfaction - 0.6 / 60.0);
          }
          if (same(p.position, p.destination)) {
            if (p.goal == "Reach front desk") {
              p.state = PersonState::Waiting;
              p.goal = "Wait for check-in";
              if (p.partyIndex == 0)
                createTask(TaskKind::CheckIn, p.id, frontDesk(), checkInWork);
            } else if (p.goal == "Reach front desk for checkout") {
              p.state = PersonState::Waiting;
              p.goal = "Wait for checkout";
              if (p.partyIndex == 0)
                createTask(TaskKind::CheckOut, p.id, frontDesk(),
                           checkInWork * 0.6);
            } else if (p.goal == "Leave hotel") {
              p.state = PersonState::CheckedOut;
              p.goal = "Departed";
            } else {
              p.state = hour >= 7 && hour < 22 ? PersonState::Idle
                                               : PersonState::Sleeping;
              p.goal = p.state == PersonState::Sleeping ? "Sleep in room"
                                                        : "Relax in room";
            }
          }
        } else if (p.state == PersonState::Waiting) {
          p.queueWaitSeconds += 1;
          p.patience = std::max(0.0, p.patience - 1.0 / 120);
          const int tolerance =
              p.queueToleranceSeconds > 0 ? p.queueToleranceSeconds : 8 * 60;
          if (p.queueWaitSeconds > tolerance) {
            p.satisfaction = std::max(0.0, p.satisfaction - 0.6 / 60.0);
            const bool receptionCovered = std::any_of(
                people.begin(), people.end(), [](const Person &person) {
                  return person.kind == PersonKind::Receptionist &&
                         person.onShift && !person.absent;
                });
            if (p.partyIndex == 0 && p.goal == "Wait for check-in" &&
                p.queueWaitSeconds > tolerance + 10 * 60) {
              if (!receptionCovered) {
                walkRelocateGuest(p);
              } else if (p.queueWaitSeconds == tolerance + 10 * 60 + 1) {
                auto *waiting = getReservation(p.reservation);
                if (waiting &&
                    !detail::remembers(psychologyOf(*waiting),
                                       ExperienceEventType::LongCheckInQueue))
                  rememberLongQueue(*waiting, p, tolerance);
              }
            }
          }
        }
        if (auto *z = getReservation(p.reservation)) {
          if (p.partyIndex != 0) {
            p.satisfaction = z->satisfaction;
            continue;
          }
          z->satisfaction = p.satisfaction;
          if (!z->checkedIn) {
            z->checkInTravelSeconds = p.travelSeconds;
            z->checkInWaitSeconds = p.queueWaitSeconds;
          }
        }
      }
  }
  void compactTransientState() {
    for (const auto &person : people)
      if (person.kind == PersonKind::Guest &&
          person.state == PersonState::CheckedOut)
        routeCache.erase(person.id);
    const auto peopleBefore = people.size();
    people.erase(std::remove_if(people.begin(), people.end(), [](const auto &p) {
                   return p.kind == PersonKind::Guest &&
                          p.state == PersonState::CheckedOut;
                 }),
                 people.end());
    if (people.size() != peopleBefore)
      rebuildPersonIndex();

    for (auto &task : tasks)
      if (task.status == TaskStatus::Completed)
        completedTaskHistory.push_back(std::move(task));
    tasks.erase(std::remove_if(tasks.begin(), tasks.end(), [](const auto &task) {
                  return task.status == TaskStatus::Completed;
                }),
                tasks.end());
    if (completedTaskHistory.size() > completedTaskHistoryLimit)
      completedTaskHistory.erase(
          completedTaskHistory.begin(),
          completedTaskHistory.begin() + static_cast<std::ptrdiff_t>(
                                             completedTaskHistory.size() -
                                             completedTaskHistoryLimit));

    for (auto &reservation : reservations)
      if (reservation.completed)
        completedReservationHistory.push_back(std::move(reservation));
    const auto reservationsBefore = reservations.size();
    reservations.erase(
        std::remove_if(reservations.begin(), reservations.end(),
                       [](const auto &reservation) {
                         return reservation.completed;
                       }),
        reservations.end());
    if (reservations.size() != reservationsBefore)
      rebuildReservationIndex();
  }
  void tickServicesWithPhysicalLabor() {
    managedHousekeepingScratch.clear();
    workingHousekeepingScratch.clear();
    managedEngineeringScratch.clear();
    workingEngineeringScratch.clear();

    const auto requiredCapacity = tasks.size();
    if (managedHousekeepingScratch.capacity() < requiredCapacity) {
      managedHousekeepingScratch.reserve(requiredCapacity);
      workingHousekeepingScratch.reserve(requiredCapacity);
      managedEngineeringScratch.reserve(requiredCapacity);
      workingEngineeringScratch.reserve(requiredCapacity);
    }

    for (const auto &task : tasks) {
      if (task.status == TaskStatus::Completed)
        continue;
      if (task.kind == TaskKind::Turnover) {
        managedHousekeepingScratch.push_back(task.targetId);
        if (task.status == TaskStatus::Working)
          workingHousekeepingScratch.push_back(task.targetId);
      } else if (task.kind == TaskKind::Repair) {
        managedEngineeringScratch.push_back(task.targetId);
        if (task.status == TaskStatus::Working)
          workingEngineeringScratch.push_back(task.targetId);
      }
    }

    managedEngineeringScratch.insert(
        managedEngineeringScratch.end(),
        preventiveManagedEngineeringScratch.begin(),
        preventiveManagedEngineeringScratch.end());
    workingEngineeringScratch.insert(
        workingEngineeringScratch.end(),
        preventiveWorkingEngineeringScratch.begin(),
        preventiveWorkingEngineeringScratch.end());

    const auto sortUnique = [](auto &values) {
      std::sort(values.begin(), values.end());
      values.erase(std::unique(values.begin(), values.end()), values.end());
    };
    sortUnique(managedHousekeepingScratch);
    sortUnique(workingHousekeepingScratch);
    sortUnique(managedEngineeringScratch);
    sortUnique(workingEngineeringScratch);

    const int engineeringConditionLossPerHour = std::clamp(
        static_cast<int>(std::llround(roomConditionLossPerDay * 100.0 / 24.0)),
        0, 10000);
    services.tickSimulationSecond(
        managedHousekeepingScratch, workingHousekeepingScratch,
        managedEngineeringScratch, workingEngineeringScratch,
        engineeringConditionLossPerHour);

    // FINAL-04 engineering owns equipment/room condition and failure pressure.
    // Mirror its hourly reliability update back into physical room state rather
    // than maintaining a second daily wear model in Simulation.
    if (services.elapsedSeconds() % 3600 == 0) {
      const auto engineering = services.engineeringSnapshot();
      for (const auto &asset : engineering.assets) {
        auto *room = getRoom(asset.id);
        if (!room)
          continue;
        room->condition =
            static_cast<double>(std::clamp(asset.condition, 0, 10000)) / 100.0;
        if (room->condition < 35.0 && room->reservationId == 0 &&
            room->status == RoomStatus::VacantReady) {
          services.synchronizeAssetConditionForSimulation(
              room->id, std::clamp(asset.condition, 0, 10000), true);
          room->status = RoomStatus::OutOfOrder;
          if (!createRoomTask(TaskKind::Repair, room->id, room->door,
                              repairWork))
            throw std::logic_error(
                "failed to mirror condition failure into FINAL-04 repair");
        }
      }
    }
  }

  void reconcileRoomServiceCompletion() {
    for (auto &room : rooms) {
      if (room.closed || room.reservationId != 0 ||
          room.status == RoomStatus::Occupied ||
          room.status == RoomStatus::Incomplete)
        continue;

      if (room.status == RoomStatus::Cleaning &&
          !std::binary_search(managedHousekeepingScratch.begin(),
                              managedHousekeepingScratch.end(), room.id) &&
          services.housekeeping().roomStatus(room.id) ==
              ServiceRoomStatus::Ready) {
        if (room.condition < 35) {
          room.status = RoomStatus::OutOfOrder;
          if (!createRoomTask(TaskKind::Repair, room.id, room.door, repairWork))
            throw std::logic_error(
                "failed to create repair after completed room turn");
        } else {
          room.status = RoomStatus::VacantReady;
        }
      }

      if (room.status == RoomStatus::OutOfOrder &&
          !std::binary_search(managedEngineeringScratch.begin(),
                              managedEngineeringScratch.end(), room.id)) {
        const auto engineeringStage =
            services.engineering().latestWorkOrderStage(
                room.id, WorkOrderType::Corrective);
        if (engineeringStage &&
            *engineeringStage == WorkOrderStage::Completed) {
          room.condition = 100;
          services.synchronizeAssetConditionForSimulation(room.id, 10000, false);
          room.status = RoomStatus::VacantDirty;
          if (!createRoomTask(TaskKind::Turnover, room.id, room.door,
                              turnoverWork))
            throw std::logic_error(
                "failed to create turnover after completed repair");
        }
      }
    }

    int available = 0;
    int occupied = 0;
    for (const auto &room : rooms)
      if (!room.closed && room.status != RoomStatus::Incomplete) {
        ++available;
        occupied += room.status == RoomStatus::Occupied;
      }
    economy.occupancy = available ? double(occupied) / available : 0;
  }

  void minute() {
    elapsed += 1;
    int minute = (elapsed / 60) % 60, hour = (elapsed / 3600) % 24,
        day = simulationDay(elapsed);
    bool hourBoundary = (elapsed % 3600) == 0;
    if (hourBoundary)
      hourlyBookings(day, hour);
    if (hourBoundary && hour == 11)
      beginDepartures(day);
    if (hourBoundary && hour == 15)
      arrivals(day);
    if (hourBoundary) {
      for (auto &o : orders)
        if (!o.delivered && o.etaDay <= day)
          o.delivered = true;
    }
    refreshBuildJobs();
    staffAndTasks();
    guests();
    if (elapsed % 300 == 0 && (hour >= 22 || hour < 7))
      disturbSleepers(day, hour);
    for (auto &elevator : buildingSystems.elevators)
      detail::tickElevator(elevator);
    compactTransientState();
    if (hour == 0 && minute == 0 && hourBoundary) {
      for (auto &p : people)
        if (p.kind != PersonKind::Guest)
          postAccruedWage(p);
      const auto util =
          std::count_if(rooms.begin(), rooms.end(),
                        [](const Room &room) {
                          return room.prefab || room.beds > 0;
                        }) *
          static_cast<std::int64_t>(utilityPerRoomDayCents);
      economy.utilityCostCents += util;
      economy.cashCents -= util;
      economy.distressed = economy.cashCents < 0;
      economy.stars = std::min(5, 1 + economy.completedStays / 15);
    }
  }
};

Simulation::Simulation(std::uint64_t seed, int w, int h, int f)
    : impl_(std::make_unique<Impl>()) {
  const auto tileCount = checkedTileCount(w, h, f);
  if (w < 4 || w > MaxMapWidth || h < 4 || h > MaxMapHeight ||
      f < 1 || f > MaxMapFloors || !tileCount)
    throw std::invalid_argument("invalid map dimensions");
  impl_->seed = seed;
  impl_->rng.seed(seed);
  impl_->services = ServiceLogisticsRuntime(seed);
  auto &serviceInventory = impl_->services.logistics();
  const auto seedServiceItem = [&](StorageKind kind, std::string_view item, int quantity) {
    if (quantity > 0 &&
        !serviceInventory.addInventory(serviceInventory.firstStorage(kind), item, quantity))
      throw std::logic_error("failed to seed service inventory");
  };
  seedServiceItem(StorageKind::CleanLinen, "clean_linen_set", impl_->inventory.linen);
  seedServiceItem(StorageKind::FloorCloset, "towel_unit", impl_->inventory.towels);
  seedServiceItem(StorageKind::FloorCloset, "amenity_kit", impl_->inventory.amenities);
  seedServiceItem(StorageKind::FloorCloset, "cleaning_chemical", impl_->inventory.chemicals);
  seedServiceItem(StorageKind::CentralStorage, "maintenance_part", impl_->inventory.parts);
  impl_->width = w;
  impl_->height = h;
  impl_->floors = f;
  impl_->map.assign(*tileCount, TileKind::Empty);
  impl_->obstacles.assign(*tileCount, 0);
  impl_->edges = EdgeMap(w, h, f);
  impl_->economy.reputation = 70;
  impl_->economy.stars = 1;
}
Simulation::~Simulation() = default;
Simulation::Simulation(Simulation &&) noexcept = default;
Simulation &Simulation::operator=(Simulation &&) noexcept = default;
Simulation::Simulation(const Simulation &o)
    : impl_(std::make_unique<Impl>(*o.impl_)) {}
Simulation &Simulation::operator=(const Simulation &o) {
  if (this != &o)
    impl_ = std::make_unique<Impl>(*o.impl_);
  return *this;
}

Simulation Simulation::tutorial(std::uint64_t seed) {
  Simulation s(seed, 32, 20, 3);
  // Scenario seed capital: enough to open the six-room starter hotel with a
  // meaningful expansion reserve after construction is posted.
  s.impl_->economy.cashCents = 5'000'000;
  for (int x = 0; x < 26; ++x)
    s.buildTile({0, x, 8}, x == 0  ? TileKind::Entrance
                           : x < 7 ? TileKind::Lobby
                                   : TileKind::Floor);
  s.buildTile({0, 2, 8}, TileKind::FrontDesk);
  s.buildTile({0, 7, 8}, TileKind::SupplyCloset);
  s.buildTile({0, 12, 8}, TileKind::Stairs);
  s.buildTile({1, 12, 8}, TileKind::Stairs);
  s.buildTile({2, 12, 8}, TileKind::Stairs);
  for (int f = 1; f < 3; ++f)
    for (int x = 2; x < 26; ++x)
      s.buildTile({f, x, 8}, x == 12 ? TileKind::Stairs : TileKind::Floor);
  for (int floor = 0; floor < 2; ++floor)
    for (int i = 0; i < 3; ++i) {
      const int x = 4 + i * 8;
      s.buildFurnishedRoom({std::to_string((floor + 1) * 100 + i + 1),
                            floor,
                            x,
                            9,
                            6,
                            6,
                            {floor, x, 9},
                            1,
                            1,
                            135.0 + i * 10 + floor * 5});
    }
  s.hireStaff({"Alex", PersonKind::Receptionist, 8, 22, 20});
  s.hireStaff({"Morgan", PersonKind::Housekeeper, 8, 16, 18});
  s.hireStaff({"Casey", PersonKind::Maintenance, 10, 12, 25});
  s.impl_->elapsed = 14 * 3600;
  s.impl_->services.synchronizeElapsedSecondsForSimulation(s.impl_->elapsed);
  s.impl_->configureTutorialFinal05();
  return s;
}
CommandResult Simulation::previewBuildTile(Position p, TileKind k) const {
  return impl_->validateBuildTile(p, k);
}

CommandResult
Simulation::previewBuildFurnishedRoom(const RoomBlueprint &b) const {
  return impl_->validateBuildFurnishedRoom(b);
}

CommandResult Simulation::buildTile(Position p, TileKind k) {
  Impl::LayoutPlan plan;
  const auto validation = impl_->validateBuildTile(p, k, &plan);
  if (!validation.ok)
    return validation;
  if (impl_->map[impl_->index(p)] == k)
    return validation;
  impl_->commitLayout(std::move(plan));
  impl_->economy.cashCents -= 500;
  impl_->economy.constructionCostCents += 500;
  return {true, "Tile built"};
}
CommandResult Simulation::buildFurnishedRoom(const RoomBlueprint &b) {
  Impl::LayoutPlan plan;
  const auto validation = impl_->validateBuildFurnishedRoom(b, &plan);
  if (!validation.ok)
    return validation;
  const auto cost = *impl_->furnishedRoomCost(b.width, b.height);
  impl_->commitLayout(std::move(plan));
  const auto &room = *impl_->roomAt(b.door);
  impl_->economy.cashCents -= cost;
  impl_->economy.constructionCostCents += cost;
  return {true,
          room.reachable ? "Furnished room opened"
                         : "Room built but lacks an entrance route",
          room.id};
}
CommandResult Simulation::hireStaff(const StaffHire &h) {
  if (!impl_->has(TileKind::Entrance))
    return {false, "Build an entrance before hiring staff"};
  if (ei(h.role) < ei(PersonKind::Receptionist) ||
      ei(h.role) > ei(PersonKind::Maintenance) || h.name.empty() ||
      !std::isfinite(h.hourlyWage) || h.hourlyWage <= 0 ||
      h.hourlyWage > 10000 || h.shiftStartHour < 0 || h.shiftStartHour > 23 ||
      h.shiftEndHour < 0 || h.shiftEndHour > 23)
    return {false, "Invalid staff details"};
  Person p;
  p.id = impl_->nextId++;
  p.name = h.name;
  p.kind = h.role;
  p.position = impl_->entrance();
  p.destination = p.position;
  p.state = PersonState::OffDuty;
  p.skill = 65;
  p.shiftStartHour = h.shiftStartHour;
  p.shiftEndHour = h.shiftEndHour;
  p.hourlyWageCents =
      static_cast<std::int64_t>(std::llround(h.hourlyWage * 100));
  p.reliability = 100.0;
  p.contract = {0, staffRole(h.role), p.hourlyWageCents, 0,
                h.shiftStartHour, h.shiftEndHour};
  impl_->people.push_back(p);
  impl_->personIndex[p.id] = impl_->people.size() - 1;
  return {true, "Staff hired", p.id};
}
std::vector<Applicant> Simulation::applicants() const {
  const int day = simulationDay(impl_->elapsed);
  auto pool = Workforce::applicantPool(impl_->seed, day);
  if (impl_->consumedApplicantDay != day)
    return pool;
  pool.erase(std::remove_if(pool.begin(), pool.end(), [&](const Applicant &a) {
               return std::find(impl_->consumedApplicantIds.begin(),
                                impl_->consumedApplicantIds.end(),
                                a.id) != impl_->consumedApplicantIds.end();
             }),
             pool.end());
  return pool;
}
HireResult Simulation::hireApplicant(ApplicantId applicantId) {
  if (!impl_->has(TileKind::Entrance))
    return {false, "Build an entrance before hiring staff", 0, applicantId};
  const int day = simulationDay(impl_->elapsed);
  if (impl_->consumedApplicantDay != day) {
    impl_->consumedApplicantDay = day;
    impl_->consumedApplicantIds.clear();
  }
  const auto pool = Workforce::applicantPool(impl_->seed, day);
  const auto found = std::find_if(pool.begin(), pool.end(),
                                  [&](const Applicant &a) {
                                    return a.id == applicantId;
                                  });
  if (found == pool.end() ||
      std::find(impl_->consumedApplicantIds.begin(),
                impl_->consumedApplicantIds.end(), applicantId) !=
          impl_->consumedApplicantIds.end())
    return {false, "Applicant is not available", 0, applicantId};
  if (impl_->economy.cashCents < impl_->onboardingCostCents)
    return {false, "Insufficient cash for onboarding", 0, applicantId};

  Person p;
  p.id = impl_->nextId++;
  p.name = found->name;
  p.kind = personKind(found->role);
  p.position = impl_->entrance();
  p.destination = p.position;
  p.state = PersonState::OffDuty;
  p.skill = found->skill;
  p.reliability = found->reliability;
  p.shiftStartHour = found->shiftStartHour;
  p.shiftEndHour = found->shiftEndHour;
  p.hourlyWageCents = found->wageExpectationCents;
  p.contract = {found->id, found->role, found->wageExpectationCents,
                impl_->onboardingCostCents, found->shiftStartHour,
                found->shiftEndHour};
  impl_->people.push_back(p);
  impl_->personIndex[p.id] = impl_->people.size() - 1;
  impl_->consumedApplicantIds.push_back(found->id);
  impl_->economy.cashCents -= impl_->onboardingCostCents;
  impl_->economy.payrollCents += impl_->onboardingCostCents;
  return {true, "Applicant hired", p.id, found->id};
}
CommandResult Simulation::fireStaff(EntityId id) {
  auto it =
      std::find_if(impl_->people.begin(), impl_->people.end(), [&](auto &p) {
        return p.id == id && p.kind != PersonKind::Guest;
      });
  if (it == impl_->people.end())
    return {false, "Employee not found"};
  impl_->tasks.erase(
      std::remove_if(impl_->tasks.begin(), impl_->tasks.end(),
                     [&](const Task &task) {
                       return task.status != TaskStatus::Completed &&
                              (task.kind == TaskKind::Break ||
                               task.kind == TaskKind::Training) &&
                              task.targetId == id;
                     }),
      impl_->tasks.end());
  for (auto &t : impl_->tasks)
    if (t.employeeId == id && t.status != TaskStatus::Completed) {
      t.employeeId = 0;
      t.status = TaskStatus::Ready;
    }
  impl_->postAccruedWage(*it);
  impl_->routeCache.erase(id);
  impl_->people.erase(it);
  impl_->rebuildPersonIndex();
  impl_->managers.erase(
      std::remove_if(impl_->managers.begin(), impl_->managers.end(),
                     [&](const ManagerAssignment &assignment) {
                       return assignment.managerId == id;
                     }),
      impl_->managers.end());
  return {true, "Staff released", id};
}
CommandResult Simulation::setStaffShift(EntityId id, int a, int b) {
  auto *p = impl_->getPerson(id);
  if (!p || p->kind == PersonKind::Guest || a < 0 || a > 23 || b < 0 || b > 23)
    return {false, "Invalid employee or shift"};
  p->shiftStartHour = a;
  p->shiftEndHour = b;
  p->contract.shiftStartHour = a;
  p->contract.shiftEndHour = b;
  return {true, "Shift updated", id};
}
CommandResult Simulation::scheduleTraining(EntityId id,
                                                   std::int64_t startSecond,
                                                   int durationMinutes) {
  auto *person = impl_->getPerson(id);
  if (!person || person->kind == PersonKind::Guest || durationMinutes <= 0 ||
      durationMinutes > 24 * 60 || startSecond < impl_->elapsed ||
      startSecond > impl_->elapsed + 30LL * 86400LL)
    return {false, "Invalid employee or training window"};
  if (person->task != 0 || person->absent)
    return {false, "Training cannot overlap active work"};
  if (std::any_of(impl_->tasks.begin(), impl_->tasks.end(), [&](const Task &task) {
        return task.kind == TaskKind::Training && task.targetId == id &&
               task.status != TaskStatus::Completed;
      }))
    return {false, "Employee already has scheduled training"};

  Task task;
  task.id = impl_->nextId++;
  task.kind = TaskKind::Training;
  task.targetId = id;
  task.target = person->position;
  task.total = task.workRemainingSeconds =
      static_cast<double>(durationMinutes * 60);
  task.notBeforeSecond = startSecond;
  task.trainingSkillGain = impl_->trainingSkillGain;
  impl_->tasks.push_back(task);
  person->trainingProgress = 0;
  return {true, "Training scheduled", task.id};
}
CommandResult Simulation::assignDepartmentManager(DepartmentId department,
                                                   EntityId employeeId) {
  if (ei(department) < ei(DepartmentId::FrontOffice) ||
      ei(department) > ei(DepartmentId::Engineering))
    return {false, "Invalid department"};
  if (employeeId == 0) {
    impl_->managers.erase(
        std::remove_if(impl_->managers.begin(), impl_->managers.end(),
                       [&](const ManagerAssignment &assignment) {
                         return assignment.department == department;
                       }),
        impl_->managers.end());
    return {true, "Department manager cleared"};
  }
  auto *employee = impl_->getPerson(employeeId);
  if (!employee || employee->kind == PersonKind::Guest ||
      staffRole(employee->kind) != departmentRole(department))
    return {false, "Manager must belong to the department"};

  auto it = std::find_if(impl_->managers.begin(), impl_->managers.end(),
                         [&](const ManagerAssignment &assignment) {
                           return assignment.department == department;
                         });
  if (it == impl_->managers.end())
    impl_->managers.push_back({department, employeeId});
  else
    it->managerId = employeeId;
  return {true, "Department manager assigned", employeeId};
}

std::vector<DepartmentView> Simulation::departments() const {
  std::vector<DepartmentView> result;
  result.reserve(allDepartments().size());
  for (const auto department : allDepartments()) {
    DepartmentView view;
    view.id = department;
    view.name = departmentName(department);
    view.role = departmentRole(department);
    const auto manager =
        std::find_if(impl_->managers.begin(), impl_->managers.end(),
                     [&](const ManagerAssignment &assignment) {
                       return assignment.department == department;
                     });
    if (manager != impl_->managers.end())
      view.managerId = manager->managerId;
    for (const auto &person : impl_->people)
      if (person.kind != PersonKind::Guest &&
          staffRole(person.kind) == view.role && person.id != view.managerId)
        view.directReports.push_back(person.id);
    std::sort(view.directReports.begin(), view.directReports.end());
    result.push_back(std::move(view));
  }
  return result;
}

DepartmentForecast Simulation::departmentForecast(DepartmentId department,
                                                   SimDay day) const {
  if (ei(department) < ei(DepartmentId::FrontOffice) ||
      ei(department) > ei(DepartmentId::Engineering) || day < 0)
    throw std::invalid_argument("invalid department forecast request");

  DepartmentForecast forecast;
  forecast.department = department;
  forecast.day = day;
  for (int bucket = 0; bucket < 4; ++bucket)
    forecast.buckets.push_back(
        {bucket * 360, (bucket + 1) * 360, 0, 0, 0});

  auto addRequired = [&](int minuteOfDay, int minutes) {
    if (minutes <= 0)
      return;
    const int bucket = std::clamp(minuteOfDay / 360, 0, 3);
    forecast.buckets[static_cast<std::size_t>(bucket)].requiredMinutes +=
        minutes;
  };
  auto roundedMinutes = [](double seconds) {
    return static_cast<int>(std::ceil(std::max(0.0, seconds) / 60.0));
  };

  if (department == DepartmentId::Housekeeping) {
    for (const auto &reservation : impl_->reservations)
      if (!reservation.completed && reservation.departureDay == day)
        addRequired(11 * 60, roundedMinutes(impl_->turnoverWork));
    if (day == simulationDay(impl_->elapsed))
      for (const auto &task : impl_->tasks)
        if (task.kind == TaskKind::Turnover &&
            task.status != TaskStatus::Completed)
          addRequired(static_cast<int>((impl_->elapsed / 60) % 1440),
                      roundedMinutes(task.workRemainingSeconds));
  } else if (department == DepartmentId::FrontOffice) {
    for (const auto &reservation : impl_->reservations) {
      if (reservation.completed)
        continue;
      if (reservation.arrivalDay == day && !reservation.checkedIn)
        addRequired(15 * 60, roundedMinutes(impl_->checkInWork));
      if (reservation.departureDay == day && !reservation.checkoutStarted)
        addRequired(11 * 60, roundedMinutes(impl_->checkInWork * 0.6));
    }
  } else {
    if (day == simulationDay(impl_->elapsed)) {
      for (const auto &task : impl_->tasks)
        if (task.kind == TaskKind::Repair &&
            task.status != TaskStatus::Completed)
          addRequired(static_cast<int>((impl_->elapsed / 60) % 1440),
                      roundedMinutes(task.workRemainingSeconds));
    } else {
      double repairSeconds{};
      int repairCount{};
      for (const auto &task : impl_->completedTaskHistory)
        if (task.kind == TaskKind::Repair) {
          repairSeconds += task.total;
          ++repairCount;
        }
      if (repairCount)
        addRequired(10 * 60, roundedMinutes(repairSeconds / repairCount));
    }
  }

  const StaffRole role = departmentRole(department);
  const std::int64_t dayStart = static_cast<std::int64_t>(day) * 86400;
  auto overlapSeconds = [](std::int64_t a0, std::int64_t a1,
                           std::int64_t b0, std::int64_t b1) {
    return std::max<std::int64_t>(0, std::min(a1, b1) - std::max(a0, b0));
  };

  for (const auto &person : impl_->people) {
    if (person.kind == PersonKind::Guest || staffRole(person.kind) != role)
      continue;
    const std::int64_t shiftDuration =
        person.shiftStartHour == person.shiftEndHour
            ? 86400
            : static_cast<std::int64_t>(
                  (person.shiftEndHour - person.shiftStartHour + 24) % 24) *
                  3600;
    for (int startOffset = -1; startOffset <= 0; ++startOffset) {
      const int startDay = day + startOffset;
      const std::int64_t shiftStart =
          static_cast<std::int64_t>(startDay) * 86400 +
          person.shiftStartHour * 3600LL;
      const std::int64_t shiftEnd = shiftStart + shiftDuration;
      const auto key = static_cast<std::int64_t>(startDay) * 24 +
                       person.shiftStartHour;
      if (person.absent && person.shiftInstanceKey == key)
        continue;

      for (std::size_t bucketIndex = 0;
           bucketIndex < forecast.buckets.size(); ++bucketIndex) {
        const auto &bucket = forecast.buckets[bucketIndex];
        const std::int64_t bucketStart = dayStart + bucket.startMinute * 60LL;
        const std::int64_t bucketEnd = dayStart + bucket.endMinute * 60LL;
        forecast.buckets[bucketIndex].scheduledMinutes +=
            static_cast<int>(overlapSeconds(shiftStart, shiftEnd, bucketStart,
                                            bucketEnd) /
                             60);
      }

      if (impl_->staffBreakAfterMinutes > 0) {
        const std::int64_t breakStart =
            shiftStart + impl_->staffBreakAfterMinutes * 60LL;
        const std::int64_t breakEnd =
            std::min<std::int64_t>(
                shiftEnd, breakStart +
                              static_cast<std::int64_t>(
                                  impl_->staffBreakDurationMinutes) *
                                  60);
        if (breakEnd > breakStart)
          for (std::size_t bucketIndex = 0;
               bucketIndex < forecast.buckets.size(); ++bucketIndex) {
            const auto &bucket = forecast.buckets[bucketIndex];
            const std::int64_t bucketStart =
                dayStart + bucket.startMinute * 60LL;
            const std::int64_t bucketEnd = dayStart + bucket.endMinute * 60LL;
            forecast.buckets[bucketIndex].scheduledMinutes -=
                static_cast<int>(overlapSeconds(breakStart, breakEnd,
                                                bucketStart, bucketEnd) /
                                 60);
          }
      }
    }

    for (const auto &task : impl_->tasks) {
      if (task.kind != TaskKind::Training || task.targetId != person.id ||
          task.status == TaskStatus::Completed)
        continue;
      const auto trainingStart = task.notBeforeSecond;
      const auto trainingEnd = trainingStart +
                               static_cast<std::int64_t>(std::ceil(task.total));
      for (std::size_t bucketIndex = 0;
           bucketIndex < forecast.buckets.size(); ++bucketIndex) {
        const auto &bucket = forecast.buckets[bucketIndex];
        const std::int64_t bucketStart = dayStart + bucket.startMinute * 60LL;
        const std::int64_t bucketEnd = dayStart + bucket.endMinute * 60LL;
        forecast.buckets[bucketIndex].scheduledMinutes -=
            static_cast<int>(overlapSeconds(trainingStart, trainingEnd,
                                            bucketStart, bucketEnd) /
                             60);
      }
    }
  }

  for (auto &bucket : forecast.buckets) {
    bucket.scheduledMinutes = std::max(0, bucket.scheduledMinutes);
    bucket.uncoveredMinutes =
        std::max(0, bucket.requiredMinutes - bucket.scheduledMinutes);
    forecast.requiredMinutes += bucket.requiredMinutes;
    forecast.scheduledMinutes += bucket.scheduledMinutes;
    forecast.uncoveredMinutes += bucket.uncoveredMinutes;
  }
  return forecast;
}

CommandResult Simulation::setRoomRate(EntityId id, double rate) {
  auto *r = impl_->getRoom(id);
  if (!r || !std::isfinite(rate) || rate < 20 || rate > 5000)
    return {false, "Room or rate invalid"};
  r->nightlyRateCents = static_cast<std::int64_t>(std::llround(rate * 100));
  r->nightlyRate = r->nightlyRateCents / 100.0;
  return {true, "Rate updated", id};
}
CommandResult Simulation::requestClean(EntityId id) {
  auto *r = impl_->getRoom(id);
  if (!r || r->reservationId != 0 || r->status == RoomStatus::Occupied ||
      r->status == RoomStatus::OutOfOrder || r->condition < 40)
    return {false, "Occupied, reserved, or closed room cannot be cleaned"};
  if (!r->diagnostics.empty())
    return {false, "Finish building this room first"};
  if (!impl_->createRoomTask(TaskKind::Turnover, id, r->door,
                             impl_->turnoverWork))
    return {false, "Housekeeping service could not accept the room turn"};
  r->status = RoomStatus::VacantDirty;
  return {true, "Cleaning requested", id};
}
CommandResult Simulation::requestRepair(EntityId id) {
  auto *r = impl_->getRoom(id);
  if (!r || r->status == RoomStatus::Occupied || r->reservationId != 0)
    return {false, "Occupied or reserved room cannot be repaired"};
  if (!r->diagnostics.empty())
    return {false, "Finish building this room first"};
  if (std::any_of(impl_->tasks.begin(), impl_->tasks.end(), [&](auto &task) {
        return task.targetId == id && task.status != TaskStatus::Completed;
      }))
    return {false, "Complete existing room service before requesting repair"};
  impl_->services.synchronizeAssetConditionForSimulation(
      id,
      std::clamp(static_cast<int>(std::llround(r->condition * 100.0)), 0,
                 10000),
      r->condition < 35);
  if (!impl_->createRoomTask(TaskKind::Repair, id, r->door,
                             impl_->repairWork))
    return {false, "Engineering service could not accept the repair"};
  r->status = RoomStatus::OutOfOrder;
  return {true, "Repair requested", id};
}
CommandResult Simulation::closeRoom(EntityId id, bool closed) {
  auto *r = impl_->getRoom(id);
  if (!r || r->status == RoomStatus::Occupied || r->reservationId != 0)
    return {false, "Occupied or reserved room cannot change availability"};
  if (!closed) {
    const bool activeRepair =
        std::any_of(impl_->tasks.begin(), impl_->tasks.end(), [&](auto &task) {
          return task.targetId == id && task.kind == TaskKind::Repair &&
                 task.status != TaskStatus::Completed;
        });
    if ((!r->closed && r->status == RoomStatus::OutOfOrder) || activeRepair ||
        r->condition < 40)
      return {false, "Room must be repaired before reopening"};
  }
  r->closed = closed;
  r->status = closed ? RoomStatus::OutOfOrder
             : !r->diagnostics.empty() ? RoomStatus::Incomplete
             : r->cleanliness >= 70    ? RoomStatus::VacantReady
                                       : RoomStatus::VacantDirty;
  return {true, closed ? "Room closed" : "Room reopened", id};
}
CommandResult Simulation::removeRoom(EntityId id) {
  auto it = std::find_if(impl_->rooms.begin(), impl_->rooms.end(),
                         [&](auto &r) { return r.id == id; });
  if (it == impl_->rooms.end() || it->status == RoomStatus::Occupied ||
      it->reservationId)
    return {false, "Room is occupied or reserved"};
  if (!it->prefab)
    return {false, "Take down the walls or doors around this room instead"};
  if (std::any_of(impl_->tasks.begin(), impl_->tasks.end(), [&](auto &task) {
        return task.targetId == id && task.status != TaskStatus::Completed;
      }))
    return {false, "Complete room service before demolition"};
  auto plan = impl_->currentPlan();
  std::erase_if(plan.objects, [&](const ConstructionObjectView &object) {
    return Impl::insidePrefab(*it, object.origin);
  });
  Impl::refreshObstacles(plan);
  for (int y = it->y; y < it->y + it->height; ++y)
    for (int x = it->x; x < it->x + it->width; ++x)
      plan.layout.map[impl_->index({it->floor, x, y})] = TileKind::Empty;
  for (int y = it->y; y < it->y + it->height; ++y)
    for (int x = it->x; x < it->x + it->width; ++x)
      Impl::dropLooseEdges(plan.layout, {it->floor, x, y});
  std::erase_if(plan.rooms, [&](const Room &room) { return room.id == id; });
  impl_->planRooms(plan);
  plan.removed.push_back(id);
  impl_->checkPlan(plan, false);
  if (!plan.problem.empty())
    return {false,
            plan.reason == ConstructionReason::ActiveDependency
                ? "Complete housekeeping or engineering work before demolition"
                : plan.problem};
  impl_->commitLayout(std::move(plan));
  return {true, "Room removed", id};
}
CommandResult Simulation::orderSupplies(const SupplyOrder &o) {
  const auto valid = [](int quantity) {
    return quantity >= 0 && quantity <= 100000;
  };
  const std::int64_t total = static_cast<std::int64_t>(o.linen) + o.towels +
                             o.amenities + o.chemicals + o.parts;
  if (!valid(o.linen) || !valid(o.towels) || !valid(o.amenities) ||
      !valid(o.chemicals) || !valid(o.parts) || total == 0)
    return {false, "Order quantities invalid"};
  std::int64_t cost = static_cast<std::int64_t>(o.linen) * 1200 +
                      static_cast<std::int64_t>(o.towels) * 500 +
                      static_cast<std::int64_t>(o.amenities) * 250 +
                      static_cast<std::int64_t>(o.chemicals) * 800 +
                      static_cast<std::int64_t>(o.parts) * 3500;
  if (impl_->economy.cashCents < cost)
    return {false, "Insufficient cash"};

  // Stage FINAL-04 logistics on a copy first. The legacy order remains in
  // place for the physical scheduler until that subsystem is retired, but a
  // player purchase must be visible to both authorities or the operations UI
  // and usable service inventory diverge immediately.
  auto stagedServices = impl_->services;
  auto &logistics = stagedServices.logistics();
  const int etaDay = simulationDay(impl_->elapsed, 2);
  const auto secondsUntilEta =
      std::max<std::int64_t>(0, static_cast<std::int64_t>(etaDay) * 86400 -
                                    impl_->elapsed);
  const int leadSeconds = static_cast<int>(
      std::min<std::int64_t>(secondsUntilEta, std::numeric_limits<int>::max()));

  const auto stageItem = [&](std::string_view item, int quantity,
                             StorageKind destinationKind) {
    if (quantity == 0)
      return true;
    const auto destination = logistics.firstStorage(destinationKind);
    if (destination == 0)
      return false;
    return logistics
        .placePurchaseOrder(item, quantity, destination, leadSeconds)
        .ok();
  };

  if (!stageItem("clean_linen_set", o.linen, StorageKind::CleanLinen) ||
      !stageItem("towel_unit", o.towels, StorageKind::CentralStorage) ||
      !stageItem("amenity_kit", o.amenities, StorageKind::CentralStorage) ||
      !stageItem("cleaning_chemical", o.chemicals, StorageKind::CentralStorage) ||
      !stageItem("maintenance_part", o.parts, StorageKind::CentralStorage))
    return {false, "Service storage cannot accept this supply order"};

  PendingOrder p;
  p.id = impl_->nextId++;
  p.items = {o.linen, o.towels, o.amenities, o.chemicals, o.parts};
  p.etaDay = etaDay;
  impl_->services = std::move(stagedServices);
  impl_->orders.push_back(p);
  impl_->economy.cashCents -= cost;
  impl_->economy.supplyCostCents += cost;
  return {true, "Order submitted", p.id};
}
void Simulation::setGuestDemandEnvironment(
    const GuestDemandEnvironment &environment) {
  const bool invalidCapture = std::any_of(
      environment.archetypeMarketCaptureBasisPoints.begin(),
      environment.archetypeMarketCaptureBasisPoints.end(),
      [](int value) { return value < 0 || value > 10000; });
  if (environment.seasonMultiplierBasisPoints < 0 ||
      environment.seasonMultiplierBasisPoints > 100000 ||
      (environment.locationScore != -1 &&
       (environment.locationScore < 0 || environment.locationScore > 100)) ||
      invalidCapture)
    throw std::invalid_argument("invalid guest demand environment");
  impl_->guestDemandEnvironment = environment;
}

GuestDemandEnvironment Simulation::guestDemandEnvironment() const noexcept {
  return impl_->guestDemandEnvironment;
}

CommandResult Simulation::loadDefinitions(std::string_view j) {
  auto d = *impl_;
  hh::assets::JsonValue root;
  try {
    root = hh::assets::parse_json(j);
  } catch (const std::exception &) {
    return {false, "Definitions must be valid JSON"};
  }
  if (!root.is_object())
    return {false, "Definitions must be a JSON object"};
  const bool initialLinenOverride = root.find("initialLinen") != nullptr;
  const bool initialTowelsOverride = root.find("initialTowels") != nullptr;
  const bool initialAmenitiesOverride = root.find("initialAmenities") != nullptr;
  const bool initialChemicalsOverride = root.find("initialChemicals") != nullptr;
  const bool initialPartsOverride = root.find("initialParts") != nullptr;
  const bool inventoryOverride =
      initialLinenOverride || initialTowelsOverride ||
      initialAmenitiesOverride || initialChemicalsOverride ||
      initialPartsOverride;
  auto number = [&](std::string_view key, double &out) {
    const auto *value = root.find(key);
    if (!value)
      return true;
    if (!value->is_number())
      return false;
    out = value->as_number();
    return std::isfinite(out);
  };
  auto integer = [&](std::string_view key, int &out) {
    double x = out;
    if (!number(key, x) || x < 0 || x > 100000 || std::floor(x) != x)
      return false;
    out = (int)x;
    return true;
  };
  if (!number("baseDemand", d.baseDemand) ||
      !integer("utilityPerRoomDayCents", d.utilityPerRoomDayCents) ||
      !number("turnoverWorkSeconds", d.turnoverWork) ||
      !number("repairWorkSeconds", d.repairWork) ||
      !number("checkInWorkSeconds", d.checkInWork) ||
      !number("guestHungerPerMinute", d.hungerRate) ||
      !number("guestRestLossPerMinute", d.restLoss) ||
      !number("roomConditionLossPerDay", d.roomConditionLossPerDay) ||
      !integer("onboardingCostCents", d.onboardingCostCents) ||
      !integer("staffBreakAfterMinutes", d.staffBreakAfterMinutes) ||
      !integer("staffBreakDurationMinutes", d.staffBreakDurationMinutes) ||
      !number("missedBreakFatiguePerHour", d.missedBreakFatiguePerHour) ||
      !number("missedBreakMoralePerHour", d.missedBreakMoralePerHour) ||
      !number("trainingSkillGain", d.trainingSkillGain) ||
      !integer("initialLinen", d.inventory.linen) ||
      !integer("initialTowels", d.inventory.towels) ||
      !integer("initialAmenities", d.inventory.amenities) ||
      !integer("initialChemicals", d.inventory.chemicals) ||
      !integer("initialParts", d.inventory.parts) || d.baseDemand < 0 ||
      d.turnoverWork <= 0 || d.repairWork <= 0 || d.checkInWork <= 0 ||
      d.roomConditionLossPerDay < 0 || d.roomConditionLossPerDay > 100 ||
      d.staffBreakDurationMinutes <= 0 ||
      d.staffBreakDurationMinutes > 24 * 60 ||
      d.missedBreakFatiguePerHour < 0 ||
      d.missedBreakFatiguePerHour > 1000 ||
      d.missedBreakMoralePerHour < 0 ||
      d.missedBreakMoralePerHour > 1000 ||
      d.trainingSkillGain < 0 || d.trainingSkillGain > 100)
    return {false, "Definition values are invalid"};

  if (inventoryOverride) {
    const auto logisticsState = d.services.logisticsSnapshot();
    const bool activePurchase = std::any_of(
        logisticsState.purchaseOrders.begin(), logisticsState.purchaseOrders.end(),
        [](const auto &order) {
          return order.state != PurchaseOrderState::Completed &&
                 order.state != PurchaseOrderState::RejectedNoCapacity &&
                 order.state != PurchaseOrderState::Cancelled;
        });
    const bool activeMove = std::any_of(
        logisticsState.stockMoves.begin(), logisticsState.stockMoves.end(),
        [](const auto &move) { return !move.completed; });
    if (activePurchase || activeMove)
      return {false,
              "Initial inventory overrides require idle service logistics"};

    auto &serviceInventory = d.services.logistics();
    const auto syncItem = [&](bool requested, std::string_view item, int target,
                              StorageKind preferredStorage) {
      if (!requested)
        return true;
      const int current = serviceInventory.inventoryUsable(item);
      if (serviceInventory.totalInventory(item) != current)
        return false;
      if (current > target)
        return serviceInventory.consumeUsable(item, current - target);
      if (current == target)
        return true;

      const int additional = target - current;
      if (serviceInventory.addToKind(preferredStorage, item, additional))
        return true;

      // Definition files describe starting scenario state, not a live
      // procurement action. Preserve legacy scenarios with intentionally large
      // starting stock by provisioning explicit overflow storage rather than
      // clipping stock or rejecting an otherwise valid definition.
      const auto overflow =
          serviceInventory.addStorage({preferredStorage, additional, true});
      return overflow != 0 &&
             serviceInventory.addInventory(overflow, item, additional);
    };

    if (!syncItem(initialLinenOverride, "clean_linen_set", d.inventory.linen,
                  StorageKind::CleanLinen) ||
        !syncItem(initialTowelsOverride, "towel_unit", d.inventory.towels,
                  StorageKind::CentralStorage) ||
        !syncItem(initialAmenitiesOverride, "amenity_kit",
                  d.inventory.amenities, StorageKind::CentralStorage) ||
        !syncItem(initialChemicalsOverride, "cleaning_chemical",
                  d.inventory.chemicals, StorageKind::CentralStorage) ||
        !syncItem(initialPartsOverride, "maintenance_part", d.inventory.parts,
                  StorageKind::CentralStorage))
      return {false, "Initial inventory could not be synchronized"};
  }

  *impl_ = std::move(d);
  return {true, "Definitions loaded"};
}
void Simulation::setStaffOptimizerEnabled(bool enabled) {
  impl_->staffOptimizerEnabled = enabled;
}

ConstructionPreview
Simulation::previewConstruction(const ConstructionCommand &command) const {
  return impl_->validateConstruction(command);
}
ConstructionResult
Simulation::executeConstruction(const ConstructionCommand &command) {
  return impl_->commitConstruction(command, true);
}
BuildQueueResult Simulation::queueBuild(const BuildPlan &plan) {
  if (plan.workSeconds <= 0 || plan.workSeconds > 7 * 86400)
    return {false, 0, ConstructionReason::InvalidCommand,
            "Build work duration is invalid"};
  const auto preview = impl_->validateConstruction(plan.construction);
  if (!preview.valid)
    return {false, 0, preview.reason, preview.message};
  BuildJobSnapshot job;
  job.id = impl_->nextId++;
  job.construction = plan.construction;
  job.reservedCashCents = preview.costCents;
  job.workSeconds = plan.workSeconds;
  impl_->economy.cashCents -= preview.costCents;
  impl_->economy.constructionCostCents += preview.costCents;
  impl_->construction.buildJobs.push_back(job);
  impl_->tryReserveBuildMaterials(impl_->construction.buildJobs.back());
  return {true, job.id, ConstructionReason::None, "Build job queued"};
}
CommandResult Simulation::cancelBuild(EntityId jobId) {
  auto *job = impl_->getBuildJob(jobId);
  if (!job || job->state == BuildJobState::Completed ||
      job->state == BuildJobState::Cancelled)
    return {false, "Build job cannot be cancelled"};
  if (job->taskId) {
    for (auto &task : impl_->tasks)
      if (task.id == job->taskId && task.status != TaskStatus::Completed) {
        if (auto *person = impl_->getPerson(task.employeeId)) {
          if (person->task == task.id) {
            person->task = 0;
            person->state = PersonState::Idle;
            person->destination = person->position;
          }
        }
        task.status = TaskStatus::Completed;
        task.employeeId = 0;
        task.blockedReason = "Build cancelled";
      }
  }
  if (!job->materialsConsumed) {
    detail::subtractMaterials(impl_->construction.reservedMaterials,
                              job->reservedMaterials);
    detail::addMaterials(impl_->construction.availableMaterials,
                         job->reservedMaterials);
    impl_->economy.cashCents += job->reservedCashCents;
    impl_->economy.constructionCostCents -= job->reservedCashCents;
  }
  job->state = BuildJobState::Cancelled;
  return {true, "Build job cancelled", jobId};
}
CommandResult
Simulation::addConstructionMaterials(const ConstructionMaterials &materials) {
  if (!detail::validMaterials(materials) || materialsZero(materials))
    return {false, "Construction material quantities are invalid"};
  ConstructionMaterials combined = impl_->construction.availableMaterials;
  detail::addMaterials(combined, materials);
  if (!detail::validMaterials(combined))
    return {false, "Construction material capacity exceeded"};
  impl_->construction.availableMaterials = combined;
  return {true, "Construction materials stocked"};
}
ConstructionSnapshot Simulation::constructionSnapshot() const {
  auto snapshot = impl_->construction;
  snapshot.edges = impl_->edges.all();
  return snapshot;
}

CommandResult Simulation::setRoomUtility(EntityId roomId, UtilityKind kind,
                                         bool connected) {
  if (!impl_->getRoom(roomId) ||
      (kind != UtilityKind::Power && kind != UtilityKind::Water))
    return {false, "Room or utility is invalid"};
  impl_->setRoomUtilityInternal(roomId, kind, connected);
  return {true, connected ? "Room utility connected" : "Room utility disconnected",
          roomId};
}
CommandResult Simulation::setRoomInfrastructure(EntityId roomId,
                                                InfrastructureKind kind,
                                                bool installed) {
  if (!impl_->getRoom(roomId))
    return {false, "Room not found"};
  auto &system = impl_->ensureRoomSystem(roomId);
  switch (kind) {
  case InfrastructureKind::Egress:
    system.egress = installed;
    break;
  case InfrastructureKind::Accessibility:
    system.accessible = installed;
    break;
  case InfrastructureKind::Fire:
    system.fireCovered = installed;
    break;
  case InfrastructureKind::Security:
    system.securityCovered = installed;
    break;
  }
  return {true, installed ? "Infrastructure installed" : "Infrastructure removed",
          roomId};
}
RoomSaleValidation Simulation::validateRoomForSale(EntityId roomId) const {
  if (!impl_->getRoom(roomId))
    return {false, {BuildingSystemReason::RoomNotFound}};
  return detail::validateRoomSystems(impl_->buildingSystems, roomId);
}
CommandResult Simulation::installElevator(const ElevatorSpec &spec) {
  if ((spec.kind != ElevatorKind::Passenger &&
       spec.kind != ElevatorKind::Service) ||
      spec.minFloor < 0 || spec.maxFloor >= impl_->floors ||
      spec.minFloor > spec.maxFloor || spec.startFloor < spec.minFloor ||
      spec.startFloor > spec.maxFloor || spec.capacity < 1 ||
      spec.capacity > 100 || spec.travelSecondsPerFloor < 1 ||
      spec.travelSecondsPerFloor > 600 || spec.doorSeconds < 1 ||
      spec.doorSeconds > 120)
    return {false, "Elevator specification is invalid"};
  ElevatorSnapshot elevator;
  elevator.id = impl_->nextId++;
  elevator.kind = spec.kind;
  elevator.minFloor = spec.minFloor;
  elevator.maxFloor = spec.maxFloor;
  elevator.currentFloor = spec.startFloor;
  elevator.targetFloor = spec.startFloor;
  elevator.capacity = spec.capacity;
  elevator.travelSecondsPerFloor = spec.travelSecondsPerFloor;
  elevator.doorSeconds = spec.doorSeconds;
  impl_->buildingSystems.elevators.push_back(elevator);
  return {true, "Elevator installed", elevator.id};
}
CommandResult Simulation::requestElevator(EntityId elevatorId, int pickupFloor,
                                          int destinationFloor) {
  auto *elevator = impl_->getElevator(elevatorId);
  if (!elevator || pickupFloor < elevator->minFloor ||
      pickupFloor > elevator->maxFloor ||
      destinationFloor < elevator->minFloor ||
      destinationFloor > elevator->maxFloor)
    return {false, "Elevator request is outside its served floors"};
  ElevatorRequestSnapshot request;
  request.id = impl_->nextId++;
  request.pickupFloor = pickupFloor;
  request.destinationFloor = destinationFloor;
  elevator->requests.push_back(request);
  return {true, "Elevator requested", request.id};
}
BuildingSystemsSnapshot Simulation::buildingSystemsSnapshot() const {
  return impl_->buildingSystems;
}

std::vector<GuestGroup> Simulation::guestGroupsSnapshot() const {
  std::unordered_map<EntityId, GuestGroup> groupsById;
  const auto consume = [&](const Reservation &reservation) {
    if (reservation.guestGroupArchive.empty())
      return;
    const auto group =
        detail::deserializeGuestGroup(reservation.guestGroupArchive);
    if (std::find(group.members.begin(), group.members.end(),
                  reservation.id) == group.members.end())
      throw std::logic_error("guest group archive omits owning guest");
    const auto [found, inserted] = groupsById.emplace(group.id, group);
    if (!inserted && found->second != group)
      throw std::logic_error(
          "guest group archive state diverged across members");
  };
  for (const auto &reservation : impl_->reservations)
    consume(reservation);
  for (const auto &reservation : impl_->completedReservationHistory)
    consume(reservation);

  std::vector<GuestGroup> groups;
  groups.reserve(groupsById.size());
  for (const auto &[id, group] : groupsById) {
    (void)id;
    const auto canonical = detail::serializeGuestGroup(group);
    for (const auto memberId : group.members) {
      const Reservation *member = nullptr;
      for (const auto &reservation : impl_->reservations)
        if (reservation.id == memberId) {
          member = &reservation;
          break;
        }
      if (!member)
        for (const auto &reservation : impl_->completedReservationHistory)
          if (reservation.id == memberId) {
            member = &reservation;
            break;
          }
      if (!member || member->guestGroupArchive != canonical)
        throw std::logic_error(
            "guest group membership is not authoritative");
    }
    groups.push_back(group);
  }
  std::sort(groups.begin(), groups.end(),
            [](const GuestGroup &a, const GuestGroup &b) {
              return a.id < b.id;
            });
  return groups;
}

CommandResult Simulation::createGuestGroup(const GuestGroup &specification) {
  if (specification.id != 0)
    return {false, "Guest group ID is assigned by the simulation", 0};

  GuestGroup group = specification;
  group.id = impl_->nextId;
  if (!detail::validGuestGroup(group))
    return {false, "Guest group specification is invalid", 0};

  std::vector<Reservation *> members;
  members.reserve(group.members.size());
  for (const auto memberId : group.members) {
    auto *reservation = impl_->getReservation(memberId);
    if (!reservation || reservation->completed ||
        reservation->walkedRelocated)
      return {false, "Guest group members must be active reservations", 0};
    if (!reservation->guestGroupArchive.empty())
      return {false, "Guest is already assigned to a group", 0};
    members.push_back(reservation);
  }

  const auto archive = detail::serializeGuestGroup(group);
  ++impl_->nextId;
  for (auto *reservation : members)
    reservation->guestGroupArchive = archive;
  return {true, "Guest group created", group.id};
}

CommandResult
Simulation::recordGuestExperience(EntityId guestId,
                                  const ExperienceEvent &event) {
  Reservation *reservation = nullptr;
  for (auto &candidate : impl_->reservations)
    if (candidate.id == guestId) {
      reservation = &candidate;
      break;
    }
  if (!reservation)
    for (auto &candidate : impl_->completedReservationHistory)
      if (candidate.id == guestId) {
        reservation = &candidate;
        break;
      }
  if (!reservation)
    return {false, "Guest psychology state not found", guestId};

  GuestPsychology service(impl_->seed);
  service.restoreGuest(guestPsychology(guestId));
  try {
    service.recordExperience(guestId, event);
    reservation->psychologyArchive =
        detail::serializeGuestPsychology(*service.snapshot(guestId));
    impl_->finalizeReview(*reservation);
  } catch (const std::exception &error) {
    return {false, error.what(), guestId};
  }
  return {true, "Guest experience recorded", guestId};
}

CommandResult
Simulation::resolveGuestComplaint(EntityId guestId, std::size_t complaintIndex,
                                  GuestRecoveryOption option) {
  const auto plan = impl_->planRecovery(guestId, complaintIndex, option);
  if (!plan.outcome)
    return {false, plan.outcome.unavailableReason, guestId};
  auto &reservation = *impl_->getReservation(guestId);

  std::string message = "Complaint resolved";
  if (option == GuestRecoveryOption::RoomUpgrade) {
    auto &better = *impl_->getRoom(impl_->upgradeFor(reservation)->id);
    better.status = RoomStatus::Occupied;
    better.reservationId = reservation.id;
    impl_->releaseUsedRoom(*impl_->getRoom(reservation.roomId));
    reservation.roomId = better.id;
    impl_->sendParty(reservation.id, better.door, "Reach assigned room");
    message += " with a move to " + better.name;
  }

  GuestPsychology service(impl_->seed);
  service.restoreGuest(plan.psychology);
  service.resolveComplaint(guestId, complaintIndex, plan.outcome.reduction);
  impl_->storePsychology(reservation, plan.psychology.satisfaction.overall,
                         *service.snapshot(guestId));
  reservation.compensationCents += plan.costCents;
  impl_->economy.guestCompensationCents += plan.costCents;
  impl_->economy.cashCents -= plan.costCents;
  return {true, message, guestId};
}

std::string Simulation::guestRecoveryUnavailableReason(
    EntityId guestId, std::size_t complaintIndex,
    GuestRecoveryOption option) const {
  return impl_->planRecovery(guestId, complaintIndex, option)
      .outcome.unavailableReason;
}

void Simulation::step(double seconds) {
  if (!std::isfinite(seconds) || seconds < 0 ||
      seconds > MaxSingleSimulationStepSeconds)
    throw std::invalid_argument("step seconds must be finite and bounded");
  impl_->remainderMillis += (std::int64_t)std::llround(seconds * 1000);
  while (impl_->remainderMillis >= 1000) {
    impl_->remainderMillis -= 1000;
    const auto revenueBefore = impl_->final05RevenueCents();
    impl_->minute();
    impl_->tickServicesWithPhysicalLabor();
    impl_->reconcileRoomServiceCompletion();
    impl_->food.tickSecond();
    impl_->events.tickSecond();
    impl_->amenities.tickSecond();
    impl_->food.pendingRoomServiceHandoffs(
        impl_->pendingRoomServiceHandoffsScratch);
    for (const auto &handoff : impl_->pendingRoomServiceHandoffsScratch)
      if (impl_->services.markRoomServiceProductionReady(
              handoff.roomServiceOrderId))
        (void)impl_->food.acknowledgeRoomServiceHandoff(
            handoff.foodOrderId);
    const auto revenueAfter = impl_->final05RevenueCents();
    if (revenueAfter < revenueBefore)
      throw std::logic_error("FINAL-05 revenue moved backwards");
    const auto revenueDelta = revenueAfter - revenueBefore;
    impl_->economy.revenueCents += revenueDelta;
    impl_->economy.cashCents += revenueDelta;
  }
}

LogisticsSnapshot Simulation::logisticsSnapshot(bool includeHistory) const {
  return impl_->services.logisticsSnapshot(includeHistory);
}
HousekeepingSnapshot Simulation::housekeepingSnapshot(bool includeHistory) const {
  return impl_->services.housekeepingSnapshot(includeHistory);
}
EngineeringSnapshot Simulation::engineeringSnapshot(bool includeHistory) const {
  return impl_->services.engineeringSnapshot(includeHistory);
}
TaskId Simulation::requestRoomTurn(RoomId roomId) {
  auto *room = impl_->getRoom(roomId);
  if (!room || room->reservationId != 0 ||
      room->status == RoomStatus::Occupied ||
      room->status == RoomStatus::OutOfOrder || room->closed ||
      room->condition < 40 || !room->diagnostics.empty())
    return 0;
  if (!impl_->createRoomTask(TaskKind::Turnover, roomId, room->door,
                             impl_->turnoverWork))
    return 0;
  room->status = RoomStatus::VacantDirty;
  const auto housekeeping = impl_->services.housekeepingSnapshot();
  const auto job = std::find_if(
      housekeeping.jobs.begin(), housekeeping.jobs.end(),
      [roomId](const HousekeepingJobView &candidate) {
        return candidate.roomId == roomId &&
               candidate.stage != HousekeepingStage::Completed;
      });
  return job == housekeeping.jobs.end() ? 0 : job->id;
}
LaundryBatchId Simulation::requestLaundryBatch(int quantity) {
  return impl_->services.requestLaundryBatch(quantity);
}
WorkOrderId Simulation::createWorkOrder(AssetId assetId, WorkOrderType type) {
  return impl_->services.createWorkOrder(assetId, type);
}
RoomServiceOrderId Simulation::placeRoomServiceOrder(
    GuestId guestId, const RoomServiceOrder &order) {
  return impl_->services.placeRoomServiceOrder(guestId, order);
}
bool Simulation::markRoomServiceProductionReady(RoomServiceOrderId orderId) {
  return impl_->services.markRoomServiceProductionReady(orderId);
}
bool Simulation::requestRoomServiceTrayPickup(RoomServiceOrderId orderId) {
  return impl_->services.requestRoomServiceTrayPickup(orderId);
}
FoodOrderId Simulation::createFoodOrder(GuestId guestId,
                                        const MenuOrder &order) {
  RoomServiceOrderId deliveryId{};
  if (order.channel == FoodOrderChannel::RoomService) {
    RoomServiceOrder delivery;
    delivery.itemCount = std::max(1, order.quantity);
    deliveryId = impl_->services.placeRoomServiceOrder(guestId, delivery);
    if (deliveryId == 0)
      return 0;
  }
  const auto id = impl_->food.createFoodOrder(guestId, order, deliveryId);
  if (id != 0 && (order.channel == FoodOrderChannel::RoomService ||
                  order.channel == FoodOrderChannel::Banquet))
    (void)impl_->food.beginProduction(id);
  return id;
}
EventQuote Simulation::quoteEvent(const EventRequest &request) const {
  return impl_->events.quoteEvent(request);
}
EventBookingId Simulation::confirmEvent(const EventRequest &request) {
  return impl_->events.confirmEvent(request);
}
AmenityReservationResult Simulation::reserveAmenity(
    GuestId guestId, const AmenityRequest &request) {
  return impl_->amenities.reserveAmenity(guestId, request);
}
FoodServiceSnapshot Simulation::foodServiceSnapshot(bool includeHistory) const {
  return impl_->food.snapshot(includeHistory);
}
EventsSnapshot Simulation::eventsSnapshot(bool includeHistory) const {
  return impl_->events.snapshot(includeHistory);
}
AmenitiesSnapshot Simulation::amenitiesSnapshot(bool includeHistory) const {
  return impl_->amenities.snapshot(includeHistory);
}

bool Simulation::isReachable(Position a, Position b) const {
  return impl_->inside(a) && impl_->inside(b) && impl_->passable(a) &&
         impl_->passable(b) && (same(a, b) || !impl_->path(a, b).empty());
}
SimulationView Simulation::view() const {
  return view(true);
}

SimulationView Simulation::view(bool includeCompletedReservationHistory) const {
  SimulationView v;
  v.elapsedSeconds = impl_->elapsed;
  v.day = simulationDay(impl_->elapsed);
  v.hour = (impl_->elapsed / 3600) % 24;
  v.width = impl_->width;
  v.height = impl_->height;
  v.floors = impl_->floors;
  v.rooms.reserve(impl_->rooms.size());
  v.people.reserve(impl_->people.size());
  v.reservations.reserve(
      impl_->reservations.size() +
      (includeCompletedReservationHistory
           ? impl_->completedReservationHistory.size()
           : 0));
  v.tasks.reserve(impl_->tasks.size() + impl_->completedTaskHistory.size());
  v.supplyOrders.reserve(impl_->orders.size());
  impl_->refreshTileViewCache();
  v.tiles = impl_->cachedTileViews;
  for (auto &r : impl_->rooms)
    v.rooms.push_back(r);
  for (auto &p : impl_->people)
    v.people.push_back(p);
  for (auto &r : impl_->reservations)
    v.reservations.push_back(r);
  if (includeCompletedReservationHistory)
    for (auto &r : impl_->completedReservationHistory)
      v.reservations.push_back(r);
  for (auto &t : impl_->tasks)
    v.tasks.push_back(t);
  for (auto &t : impl_->completedTaskHistory)
    v.tasks.push_back(t);
  v.reviews = impl_->reviews;
  // Public inventory is the canonical FINAL-04 usable stock. The legacy
  // inventory remains private scheduler/save compatibility state until the
  // physical pickup path is fully migrated.
  const auto &logistics = impl_->services.logistics();
  v.inventory = {
      logistics.inventoryUsable("clean_linen_set"),
      logistics.inventoryUsable("towel_unit"),
      logistics.inventoryUsable("amenity_kit"),
      logistics.inventoryUsable("cleaning_chemical"),
      logistics.inventoryUsable("maintenance_part")};
  v.economy = impl_->economy;
  for (auto &o : impl_->orders)
    v.supplyOrders.push_back(o);
  v.departments = departments();
  return v;
}

std::string Simulation::save() const {
  std::ostringstream o;
  o << std::setprecision(17) << "HHGS 14 " << impl_->seed << ' ' << impl_->width
    << ' ' << impl_->height << ' ' << impl_->floors << ' ' << impl_->elapsed
    << ' ' << impl_->remainderMillis << ' ' << impl_->nextId << ' '
    << impl_->baseDemand << ' ' << impl_->utilityPerRoomDayCents << ' '
    << impl_->turnoverWork << ' ' << impl_->repairWork << ' '
    << impl_->checkInWork << ' ' << impl_->hungerRate << ' ' << impl_->restLoss
    << ' ' << impl_->roomConditionLossPerDay << '\n'
    << impl_->rng << '\n';
  o << impl_->map.size();
  for (auto x : impl_->map)
    o << ' ' << ei(x);
  o << '\n';
  auto inv = [&](const InventoryView &x) {
    o << x.linen << ' ' << x.towels << ' ' << x.amenities << ' ' << x.chemicals
      << ' ' << x.parts;
  };
  inv(impl_->inventory);
  o << '\n';
  auto &e = impl_->economy;
  o << e.cashCents << ' ' << e.revenueCents << ' ' << e.payrollCents << ' '
    << e.supplyCostCents << ' ' << e.constructionCostCents << ' '
    << e.utilityCostCents << ' ' << e.occupancy << ' ' << e.reputation << ' '
    << e.completedStays << ' ' << e.stars << ' ' << e.distressed << '\n';
  o << impl_->rooms.size() << '\n';
  for (auto &r : impl_->rooms)
    o << r.id << ' ' << std::quoted(r.name) << ' ' << r.door.floor << ' '
      << r.door.x << ' ' << r.door.y << ' ' << ei(r.status) << ' ' << r.floor
      << ' ' << r.x << ' ' << r.y << ' ' << r.width << ' ' << r.height << ' '
      << r.beds << ' ' << r.baths << ' ' << r.cleanliness << ' ' << r.condition
      << ' ' << r.nightlyRateCents << ' ' << r.reservationId << ' '
      << r.reachable << ' ' << r.closed << '\n';
  o << impl_->people.size() << '\n';
  for (auto &p : impl_->people)
    o << p.id << ' ' << std::quoted(p.name) << ' ' << ei(p.kind) << ' '
      << ei(p.state) << ' ' << p.position.floor << ' ' << p.position.x << ' '
      << p.position.y << ' ' << p.destination.floor << ' ' << p.destination.x
      << ' ' << p.destination.y << ' ' << p.fatigue << ' ' << p.satisfaction
      << ' ' << p.hunger << ' ' << p.rest << ' ' << p.patience << ' ' << p.skill
      << ' ' << p.shiftStartHour << ' ' << p.shiftEndHour << ' '
      << p.travelSeconds << ' ' << p.queueWaitSeconds << ' '
      << std::quoted(p.goal) << ' ' << p.onShift << ' ' << p.hourlyWageCents
      << ' ' << p.reservation << ' ' << p.task << ' ' << p.accruedWageUnits
      << '\n';
  o << impl_->reservations.size() + impl_->completedReservationHistory.size()
    << '\n';
  for (auto &r : impl_->reservations)
    o << r.id << ' ' << std::quoted(r.guestName) << ' ' << r.roomId << ' '
      << r.arrivalDay << ' ' << r.departureDay << ' ' << r.nightlyRateCents
      << ' ' << r.checkedIn << ' ' << r.completed << ' ' << r.satisfaction
      << ' ' << r.arrived << ' ' << r.checkoutStarted << ' '
      << r.checkoutCleanliness << '\n';
  for (auto &r : impl_->completedReservationHistory)
    o << r.id << ' ' << std::quoted(r.guestName) << ' ' << r.roomId << ' '
      << r.arrivalDay << ' ' << r.departureDay << ' ' << r.nightlyRateCents
      << ' ' << r.checkedIn << ' ' << r.completed << ' ' << r.satisfaction
      << ' ' << r.arrived << ' ' << r.checkoutStarted << ' '
      << r.checkoutCleanliness << '\n';
  o << impl_->tasks.size() + impl_->completedTaskHistory.size() << '\n';
  for (auto &t : impl_->tasks)
    o << t.id << ' ' << ei(t.kind) << ' ' << ei(t.status) << ' ' << t.targetId
      << ' ' << t.employeeId << ' ' << t.target.floor << ' ' << t.target.x
      << ' ' << t.target.y << ' ' << t.workRemainingSeconds << ' '
      << std::quoted(t.blockedReason) << ' ' << t.total << ' '
      << t.resourcesClaimed << '\n';
  for (auto &t : impl_->completedTaskHistory)
    o << t.id << ' ' << ei(t.kind) << ' ' << ei(t.status) << ' ' << t.targetId
      << ' ' << t.employeeId << ' ' << t.target.floor << ' ' << t.target.x
      << ' ' << t.target.y << ' ' << t.workRemainingSeconds << ' '
      << std::quoted(t.blockedReason) << ' ' << t.total << ' '
      << t.resourcesClaimed << '\n';
  o << impl_->reviews.size() << '\n';
  for (auto &r : impl_->reviews)
    o << r.reservationId << ' ' << r.day << ' ' << r.score << ' '
      << std::quoted(r.text) << '\n';
  o << impl_->orders.size() << '\n';
  for (auto &p : impl_->orders) {
    o << p.id << ' ';
    inv(p.items);
    o << ' ' << p.etaDay << ' ' << p.delivered << '\n';
  }
  const auto serviceState = impl_->services.save();
  o << "FINAL04 " << serviceState.size() << '\n';
  o.write(serviceState.data(), static_cast<std::streamsize>(serviceState.size()));
  o << '\n';
  const auto foodState = impl_->food.save();
  o << "FINAL05_FOOD " << foodState.size() << '\n';
  o.write(foodState.data(), static_cast<std::streamsize>(foodState.size()));
  o << '\n';
  const auto eventState = impl_->events.save();
  o << "FINAL05_EVENTS " << eventState.size() << '\n';
  o.write(eventState.data(), static_cast<std::streamsize>(eventState.size()));
  o << '\n';
  const auto amenityState = impl_->amenities.save();
  o << "FINAL05_AMENITIES " << amenityState.size() << '\n';
  o.write(amenityState.data(), static_cast<std::streamsize>(amenityState.size()));
  o << '\n';

  std::ostringstream constructionStateStream;
  constructionStateStream << std::setprecision(17);
  auto writeMaterials = [&](const ConstructionMaterials &materials) {
    constructionStateStream << materials.lumber << ' ' << materials.drywall
                            << ' ' << materials.electrical << ' '
                            << materials.plumbing << ' ' << materials.hardware;
  };
  constructionStateStream << impl_->construction.objects.size() << '\n';
  for (const auto &object : impl_->construction.objects)
    constructionStateStream
        << object.id << ' ' << std::quoted(object.typeId) << ' '
        << object.origin.floor << ' ' << object.origin.x << ' '
        << object.origin.y << ' ' << object.width << ' ' << object.height
        << ' ' << object.rotationQuarterTurns << ' '
        << object.blocksMovement << '\n';
  writeMaterials(impl_->construction.availableMaterials);
  constructionStateStream << '\n';
  writeMaterials(impl_->construction.reservedMaterials);
  constructionStateStream << '\n'
                          << impl_->construction.buildJobs.size() << '\n';
  for (const auto &job : impl_->construction.buildJobs) {
    constructionStateStream
        << job.id << ' ' << ei(job.state) << ' ' << job.reservedCashCents
        << ' ' << job.workSeconds << ' ' << job.materialsConsumed << ' '
        << job.taskId << ' ' << std::quoted(job.blockedReason) << ' ';
    writeMaterials(job.reservedMaterials);
    constructionStateStream << ' ' << job.construction.placements.size();
    for (const auto &placement : job.construction.placements)
      constructionStateStream
          << ' ' << std::quoted(placement.typeId) << ' '
          << placement.origin.floor << ' ' << placement.origin.x << ' '
          << placement.origin.y << ' ' << placement.rotationQuarterTurns;
    constructionStateStream
        << ' ' << job.construction.removeObjectIds.size();
    for (const auto id : job.construction.removeObjectIds)
      constructionStateStream << ' ' << id;
    constructionStateStream << '\n';
  }

  constructionStateStream << impl_->buildingSystems.utilityNodes.size()
                          << '\n';
  for (const auto &node : impl_->buildingSystems.utilityNodes)
    constructionStateStream
        << node.id << ' ' << ei(node.kind) << ' ' << node.roomId << ' '
        << node.source << ' ' << node.capacity << ' ' << node.load << '\n';
  constructionStateStream << impl_->buildingSystems.utilityEdges.size()
                          << '\n';
  for (const auto &edge : impl_->buildingSystems.utilityEdges)
    constructionStateStream << edge.from << ' ' << edge.to << '\n';
  constructionStateStream << impl_->buildingSystems.rooms.size() << '\n';
  for (const auto &room : impl_->buildingSystems.rooms)
    constructionStateStream
        << room.roomId << ' ' << room.powerConnected << ' '
        << room.waterConnected << ' ' << room.egress << ' '
        << room.accessible << ' ' << room.fireCovered << ' '
        << room.securityCovered << '\n';
  constructionStateStream << impl_->buildingSystems.elevators.size() << '\n';
  for (const auto &elevator : impl_->buildingSystems.elevators) {
    constructionStateStream
        << elevator.id << ' ' << ei(elevator.kind) << ' '
        << elevator.minFloor << ' ' << elevator.maxFloor << ' '
        << elevator.currentFloor << ' ' << elevator.targetFloor << ' '
        << elevator.capacity << ' ' << elevator.travelSecondsPerFloor << ' '
        << elevator.doorSeconds << ' ' << ei(elevator.state) << ' '
        << elevator.phaseSecondsRemaining << ' '
        << elevator.activeRequestId << ' ' << elevator.requests.size();
    for (const auto &request : elevator.requests)
      constructionStateStream << ' ' << request.id << ' '
                              << request.pickupFloor << ' '
                              << request.destinationFloor << ' '
                              << request.boarded;
    constructionStateStream << '\n';
  }
  const auto constructionState = constructionStateStream.str();
  o << "FINAL01_CONSTRUCTION " << constructionState.size() << '\n';
  o.write(constructionState.data(),
          static_cast<std::streamsize>(constructionState.size()));
  o << '\n';

  std::ostringstream workforce;
  workforce << std::setprecision(17)
            << impl_->onboardingCostCents << ' '
            << impl_->staffBreakAfterMinutes << ' '
            << impl_->staffBreakDurationMinutes << ' '
            << impl_->missedBreakFatiguePerHour << ' '
            << impl_->missedBreakMoralePerHour << ' '
            << impl_->trainingSkillGain << ' '
            << impl_->consumedApplicantDay << ' '
            << impl_->staffOptimizerEnabled << '\n';
  workforce << impl_->consumedApplicantIds.size();
  for (const auto id : impl_->consumedApplicantIds)
    workforce << ' ' << id;
  workforce << '\n';
  workforce << impl_->managers.size() << '\n';
  for (const auto &manager : impl_->managers)
    workforce << ei(manager.department) << ' ' << manager.managerId << '\n';
  workforce << impl_->people.size() << '\n';
  for (const auto &person : impl_->people)
    workforce << person.id << ' ' << person.reliability << ' ' << person.morale
              << ' ' << person.absent << ' ' << person.onBreak << ' '
              << person.inTraining << ' ' << person.breakMinutesTakenToday
              << ' ' << person.trainingProgress << ' '
              << person.shiftWorkedSeconds << ' ' << person.shiftInstanceKey
              << ' ' << person.breakTaskCreated << ' '
              << person.contract.sourceApplicantId << ' '
              << ei(person.contract.role) << ' '
              << person.contract.hourlyWageCents << ' '
              << person.contract.onboardingCostCents << ' '
              << person.contract.shiftStartHour << ' '
              << person.contract.shiftEndHour << '\n';
  const auto writeWorkforceTask = [&](const Task &task) {
    workforce << task.id << ' ' << task.notBeforeSecond << ' '
              << task.trainingSkillGain << '\n';
  };
  workforce << impl_->tasks.size() + impl_->completedTaskHistory.size() << '\n';
  for (const auto &task : impl_->tasks)
    writeWorkforceTask(task);
  for (const auto &task : impl_->completedTaskHistory)
    writeWorkforceTask(task);
  const auto workforceState = workforce.str();
  o << "FINAL03_WORKFORCE " << workforceState.size() << '\n';
  o.write(workforceState.data(),
          static_cast<std::streamsize>(workforceState.size()));
  o << '\n';

  std::ostringstream psychology;
  psychology << std::setprecision(17);
  const std::size_t psychologyCount =
      impl_->reservations.size() + impl_->completedReservationHistory.size();
  psychology << psychologyCount << '\n';
  const auto writePsychology = [&](const Reservation &reservation) {
    psychology << reservation.id << ' ';
    writeGuestProfile(psychology, reservation.profile);
    psychology << ' ' << std::quoted(reservation.psychologyArchive) << ' '
               << std::quoted(reservation.guestGroupArchive) << '\n';
  };
  for (const auto &reservation : impl_->reservations)
    writePsychology(reservation);
  for (const auto &reservation : impl_->completedReservationHistory)
    writePsychology(reservation);
  const auto psychologyState = psychology.str();
  o << "FINAL02_PSYCHOLOGY " << psychologyState.size() << '\n';
  o.write(psychologyState.data(),
          static_cast<std::streamsize>(psychologyState.size()));
  o << '\n';

  std::ostringstream checkInState;
  checkInState << psychologyCount << '\n';
  const auto writeCheckInState = [&](const Reservation &reservation) {
    checkInState << reservation.id << ' ' << reservation.checkInTravelSeconds
                 << ' ' << reservation.checkInWaitSeconds << ' '
                 << reservation.walkedRelocated << '\n';
  };
  for (const auto &reservation : impl_->reservations)
    writeCheckInState(reservation);
  for (const auto &reservation : impl_->completedReservationHistory)
    writeCheckInState(reservation);
  const auto checkInStateData = checkInState.str();
  o << "RESERVATION_CHECKIN_STATE " << checkInStateData.size() << '\n';
  o.write(checkInStateData.data(),
          static_cast<std::streamsize>(checkInStateData.size()));
  o << '\n';

  std::ostringstream stays;
  stays << impl_->economy.guestCompensationCents << ' ' << psychologyCount
        << '\n';
  const auto writeStay = [&](const Reservation &reservation) {
    stays << reservation.id << ' ' << reservation.partySize << ' '
          << reservation.compensationCents << ' '
          << reservation.lastNoiseNight << '\n';
  };
  for (const auto &reservation : impl_->reservations)
    writeStay(reservation);
  for (const auto &reservation : impl_->completedReservationHistory)
    writeStay(reservation);
  stays << std::count_if(impl_->people.begin(), impl_->people.end(),
                         [](const Person &person) {
                           return person.partyIndex != 0;
                         })
        << '\n';
  for (const auto &person : impl_->people)
    if (person.partyIndex != 0)
      stays << person.id << ' ' << person.partyIndex << '\n';
  const auto stayState = stays.str();
  o << "GUEST_STAYS " << stayState.size() << '\n' << stayState << '\n';

  std::ostringstream topology;
  const auto writeEdges = [&](const std::vector<ConstructionEdgeView> &edges) {
    topology << edges.size();
    for (const auto &[edge, kind] : edges)
      topology << ' ' << edge.floor << ' ' << edge.x << ' ' << edge.y << ' '
               << ei(edge.axis) << ' ' << ei(kind);
    topology << '\n';
  };
  writeEdges(impl_->edges.all());
  for (const auto &job : impl_->construction.buildJobs)
    writeEdges(job.construction.edges);
  // One tile names an enclosed room; the rest follows from the walls.
  topology << std::count_if(impl_->rooms.begin(), impl_->rooms.end(),
                            [](const Room &room) { return !room.prefab; })
           << '\n';
  for (const auto &room : impl_->rooms)
    if (!room.prefab)
      topology << room.id << ' ' << room.tiles.front().x << ' '
               << room.tiles.front().y << '\n';
  const auto topologyState = topology.str();
  o << "ROOM_TOPOLOGY " << topologyState.size() << '\n'
    << topologyState << '\n';
  return o.str();
}
namespace {
// Reads one "TAG bytes\n<bytes>\n" block written by Simulation::save.
std::string readSaveSection(std::istream &in, std::string_view expected) {
  std::string tag;
  std::size_t bytes{};
  in >> tag >> bytes;
  if (!in || tag != expected || bytes > 32 * 1024 * 1024 || in.get() != '\n')
    throw std::invalid_argument("invalid save section");
  std::string state(bytes, '\0');
  in.read(state.data(), static_cast<std::streamsize>(bytes));
  if (!in || static_cast<std::size_t>(in.gcount()) != bytes ||
      in.get() != '\n')
    throw std::invalid_argument("truncated save section");
  return state;
}
} // namespace

Simulation Simulation::load(std::string_view data) {
  try {
    return loadSave(data);
  } catch (const std::invalid_argument &error) {
    // Two unmerged test builds wrote their own layouts under these numbers.
    if (data.starts_with("HHGS 10 ") || data.starts_with("HHGS 11 "))
      throw std::invalid_argument(
          std::string(error.what()) +
          " (saves from the guest and construction test builds cannot be "
          "opened)");
    throw;
  }
}

Simulation Simulation::loadSave(std::string_view data) {
  if (data.size() > 64 * 1024 * 1024)
    throw std::invalid_argument("simulation save too large");
  std::istringstream i{std::string(data)};
  std::string magic;
  int version, w, h, f;
  i >> magic >> version;
  if (magic != "HHGS" || version < 2 || version > 14)
    throw std::invalid_argument("unsupported simulation save");
  std::uint64_t seed;
  i >> seed >> w >> h >> f;
  if (w < 4 || w > MaxMapWidth || h < 4 || h > MaxMapHeight ||
      f < 1 || f > MaxMapFloors)
    throw std::invalid_argument("invalid saved map dimensions");
  Simulation s(seed, w, h, f);
  auto &d = *s.impl_;
  i >> d.elapsed >> d.remainderMillis >> d.nextId >> d.baseDemand >>
      d.utilityPerRoomDayCents >> d.turnoverWork >> d.repairWork >>
      d.checkInWork >> d.hungerRate >> d.restLoss;
  if (version >= 5)
    i >> d.roomConditionLossPerDay;
  i >> d.rng;
  if (!i || d.elapsed < 0 || d.remainderMillis < 0 ||
      d.remainderMillis >= 1000 || d.nextId == 0 ||
      !std::isfinite(d.baseDemand) || d.baseDemand < 0 ||
      d.utilityPerRoomDayCents < 0 || !std::isfinite(d.turnoverWork) ||
      d.turnoverWork <= 0 || !std::isfinite(d.repairWork) ||
      d.repairWork <= 0 || !std::isfinite(d.checkInWork) ||
      d.checkInWork <= 0 || !std::isfinite(d.hungerRate) || d.hungerRate < 0 ||
      !std::isfinite(d.restLoss) || d.restLoss < 0 ||
      !std::isfinite(d.roomConditionLossPerDay) ||
      d.roomConditionLossPerDay < 0 || d.roomConditionLossPerDay > 100)
    throw std::invalid_argument("invalid saved simulation settings");
  size_t n;
  i >> n;
  if (n != (size_t)w * h * f)
    throw std::invalid_argument("invalid saved tile count");
  d.map.resize(n);
  for (auto &x : d.map) {
    int q;
    i >> q;
    if (q < ei(TileKind::Empty) || q > ei(TileKind::Lobby))
      throw std::invalid_argument("invalid saved tile");
    x = (TileKind)q;
  }
  auto inv = [&](InventoryView &x) {
    i >> x.linen >> x.towels >> x.amenities >> x.chemicals >> x.parts;
  };
  inv(d.inventory);
  if (d.inventory.linen < 0 || d.inventory.towels < 0 ||
      d.inventory.amenities < 0 || d.inventory.chemicals < 0 ||
      d.inventory.parts < 0)
    throw std::invalid_argument("invalid saved inventory");
  auto &e = d.economy;
  i >> e.cashCents >> e.revenueCents >> e.payrollCents >> e.supplyCostCents >>
      e.constructionCostCents >> e.utilityCostCents >> e.occupancy >>
      e.reputation >> e.completedStays >> e.stars >> e.distressed;
  if (!i || !std::isfinite(e.occupancy) || e.occupancy < 0 || e.occupancy > 1 ||
      !std::isfinite(e.reputation) || e.reputation < 0 || e.reputation > 100 ||
      e.completedStays < 0 || e.stars < 1 || e.stars > 5)
    throw std::invalid_argument("invalid saved economy");
  i >> n;
  if (n > 100000)
    throw std::invalid_argument("too many saved rooms");
  d.rooms.resize(n);
  for (auto &r : d.rooms) {
    int st;
    double legacyNightlyRate{};
    i >> r.id >> std::quoted(r.name) >> r.door.floor >> r.door.x >> r.door.y >>
        st >> r.floor >> r.x >> r.y >> r.width >> r.height >> r.beds >>
        r.baths >> r.cleanliness >> r.condition;
    if (version >= 6)
      i >> r.nightlyRateCents;
    else
      i >> legacyNightlyRate;
    i >> r.reservationId >> r.reachable >> r.closed;
    if (version < 6) {
      if (!std::isfinite(legacyNightlyRate) || legacyNightlyRate <= 0 ||
          legacyNightlyRate > 5000)
        throw std::invalid_argument("invalid saved room rate");
      r.nightlyRateCents =
          static_cast<std::int64_t>(std::llround(legacyNightlyRate * 100.0));
    }
    r.nightlyRate = r.nightlyRateCents / 100.0;
    if (st < ei(RoomStatus::Incomplete) || st > ei(RoomStatus::OutOfOrder) ||
        r.width < 1 || r.height < 1 || r.beds < 0 || r.baths < 0 ||
        !d.inside(r.door) ||
        !d.roomFootprintBounds(r.floor, r.x, r.y, r.width, r.height) ||
        !std::isfinite(r.cleanliness) || !std::isfinite(r.condition) ||
        r.nightlyRateCents <= 0 || r.nightlyRateCents > 500000)
      throw std::invalid_argument("invalid saved room");
    r.status = static_cast<RoomStatus>(st);
  }
  i >> n;
  if (n > 100000)
    throw std::invalid_argument("too many saved people");
  d.people.resize(n);
  for (auto &p : d.people) {
    int k, st;
    double legacyWage{};
    std::int64_t legacyAccruedWageMicros{};
    i >> p.id >> std::quoted(p.name) >> k >> st >> p.position.floor >>
        p.position.x >> p.position.y >> p.destination.floor >>
        p.destination.x >> p.destination.y >> p.fatigue >> p.satisfaction >>
        p.hunger >> p.rest >> p.patience >> p.skill >> p.shiftStartHour >>
        p.shiftEndHour;
    if (version >= 3)
      i >> p.travelSeconds;
    i >> p.queueWaitSeconds >> std::quoted(p.goal) >> p.onShift;
    if (version >= 6)
      i >> p.hourlyWageCents;
    else
      i >> legacyWage;
    i >> p.reservation >> p.task;
    p.reservationId = p.reservation;
    if (version >= 6)
      i >> p.accruedWageUnits;
    else
      i >> legacyAccruedWageMicros;
    if (version < 6) {
      if (!std::isfinite(legacyWage) || legacyWage < 0 || legacyWage > 10000 ||
          legacyAccruedWageMicros < 0 ||
          legacyAccruedWageMicros > 1000000000000000LL)
        throw std::invalid_argument("invalid legacy saved wage");
      p.hourlyWageCents =
          static_cast<std::int64_t>(std::llround(legacyWage * 100.0));
      p.accruedWageUnits = (legacyAccruedWageMicros * 36 + 50) / 100;
    }
    if (k < ei(PersonKind::Guest) || k > ei(PersonKind::Maintenance) ||
        st < ei(PersonState::OffDuty) || st > ei(PersonState::CheckedOut) ||
        !d.inside(p.position) || !d.inside(p.destination) ||
        !std::isfinite(p.fatigue) || p.fatigue < 0 || p.fatigue > 100 ||
        !std::isfinite(p.satisfaction) || p.satisfaction < 0 ||
        p.satisfaction > 100 || !std::isfinite(p.hunger) || p.hunger < 0 ||
        p.hunger > 100 || !std::isfinite(p.rest) || p.rest < 0 ||
        p.rest > 100 || !std::isfinite(p.patience) || p.patience < 0 ||
        p.patience > 100 || !std::isfinite(p.skill) || p.skill < 0 ||
        p.skill > 100 || p.shiftStartHour < 0 || p.shiftStartHour > 23 ||
        p.shiftEndHour < 0 || p.shiftEndHour > 23 || p.travelSeconds < 0 ||
        p.queueWaitSeconds < 0 || p.hourlyWageCents < 0 ||
        p.hourlyWageCents > 1000000 || p.accruedWageUnits < 0)
      throw std::invalid_argument("invalid saved person");
    p.kind = static_cast<PersonKind>(k);
    p.state = static_cast<PersonState>(st);
  }
  i >> n;
  if (n > 100000)
    throw std::invalid_argument("too many saved reservations");
  d.reservations.resize(n);
  for (auto &r : d.reservations) {
    double legacyNightlyRate{};
    i >> r.id >> std::quoted(r.guestName) >> r.roomId >> r.arrivalDay >>
        r.departureDay;
    if (version >= 6)
      i >> r.nightlyRateCents;
    else
      i >> legacyNightlyRate;
    i >> r.checkedIn >> r.completed >> r.satisfaction >> r.arrived;
    if (version >= 4)
      i >> r.checkoutStarted >> r.checkoutCleanliness;
    else if (r.completed)
      r.checkoutStarted = true;
    if (version < 6) {
      if (!std::isfinite(legacyNightlyRate) || legacyNightlyRate <= 0 ||
          legacyNightlyRate > 5000)
        throw std::invalid_argument("invalid saved reservation rate");
      r.nightlyRateCents =
          static_cast<std::int64_t>(std::llround(legacyNightlyRate * 100.0));
    }
    r.nightlyRate = r.nightlyRateCents / 100.0;
  }
  for (const auto &r : d.reservations)
    if (r.arrivalDay < 0 || r.departureDay <= r.arrivalDay ||
        r.nightlyRateCents <= 0 || r.nightlyRateCents > 500000 ||
        !std::isfinite(r.satisfaction) || r.satisfaction < 0 ||
        r.satisfaction > 100 || !std::isfinite(r.checkoutCleanliness) ||
        r.checkoutCleanliness < 0 || r.checkoutCleanliness > 100 ||
        r.checkInTravelSeconds < 0 || r.checkInWaitSeconds < 0 ||
        (r.walkedRelocated && (r.checkedIn || !r.completed)))
      throw std::invalid_argument("invalid saved reservation");
  i >> n;
  if (n > 100000)
    throw std::invalid_argument("too many saved tasks");
  d.tasks.resize(n);
  for (auto &t : d.tasks) {
    int k, st;
    i >> t.id >> k >> st >> t.targetId >> t.employeeId >> t.target.floor >>
        t.target.x >> t.target.y >> t.workRemainingSeconds >>
        std::quoted(t.blockedReason) >> t.total >> t.resourcesClaimed;
    const bool completed = st == ei(TaskStatus::Completed);
    if (k < ei(TaskKind::CheckIn) || k > ei(TaskKind::Training) ||
        st < ei(TaskStatus::Ready) || st > ei(TaskStatus::Completed) ||
        !d.inside(t.target) || !std::isfinite(t.workRemainingSeconds) ||
        !std::isfinite(t.total) || t.total <= 0 ||
        (completed ? t.workRemainingSeconds > 0
                   : (t.workRemainingSeconds <= 0 ||
                      t.workRemainingSeconds > t.total)))
      throw std::invalid_argument("invalid saved task");
    t.kind = static_cast<TaskKind>(k);
    t.status = static_cast<TaskStatus>(st);
  }
  i >> n;
  if (n > 100000)
    throw std::invalid_argument("too many saved reviews");
  d.reviews.resize(n);
  for (auto &r : d.reviews)
    i >> r.reservationId >> r.day >> r.score >> std::quoted(r.text);
  for (const auto &r : d.reviews)
    if (r.day < 0 || r.score < 0 || r.score > 100)
      throw std::invalid_argument("invalid saved review");
  i >> n;
  if (n > 100000)
    throw std::invalid_argument("too many saved orders");
  d.orders.resize(n);
  for (auto &p : d.orders) {
    i >> p.id;
    inv(p.items);
    i >> p.etaDay >> p.delivered;
    if (p.items.linen < 0 || p.items.towels < 0 || p.items.amenities < 0 ||
        p.items.chemicals < 0 || p.items.parts < 0 || p.etaDay < 0)
      throw std::invalid_argument("invalid saved order");
  }
  if (version >= 8) {
    std::string final04Tag;
    std::size_t serviceBytes{};
    i >> final04Tag >> serviceBytes;
    if (!i || final04Tag != "FINAL04" || serviceBytes > 16 * 1024 * 1024)
      throw std::invalid_argument("invalid FINAL-04 save section");
    if (i.get() != '\n')
      throw std::invalid_argument("invalid FINAL-04 save delimiter");
    std::string serviceState(serviceBytes, '\0');
    i.read(serviceState.data(), static_cast<std::streamsize>(serviceBytes));
    if (!i || static_cast<std::size_t>(i.gcount()) != serviceBytes)
      throw std::invalid_argument("truncated FINAL-04 save section");
    d.services = ServiceLogisticsRuntime::load(serviceState);
    if (i.get() != '\n')
      throw std::invalid_argument("invalid FINAL-04 save terminator");
  } else {
    for (const auto &room : d.rooms) {
      d.services.registerRoom(
          room.id, room.status == RoomStatus::VacantReady ? ServiceRoomStatus::Ready
                                                          : ServiceRoomStatus::Blocked);
      d.services.registerAsset(
          room.id,
          std::clamp(static_cast<int>(std::llround(room.condition * 100.0)), 0, 10000));
    }
    d.services.synchronizeElapsedSecondsForSimulation(d.elapsed);
  }
  if (d.services.elapsedSeconds() != d.elapsed ||
      d.services.registeredRoomCount() != d.rooms.size() ||
      d.services.registeredAssetCount() != d.rooms.size())
    throw std::invalid_argument("FINAL-04 state does not match simulation");
  for (const auto &room : d.rooms)
    if (!d.services.hasRegisteredRoom(room.id) ||
        !d.services.hasRegisteredAsset(room.id))
      throw std::invalid_argument("FINAL-04 room registrations do not match simulation");

  if (version >= 9) {
    auto readFinal05Section = [&](std::string_view expected) {
      std::string tag;
      std::size_t bytes{};
      i >> tag >> bytes;
      if (!i || tag != expected || bytes > 16 * 1024 * 1024)
        throw std::invalid_argument("invalid FINAL-05 save section");
      if (i.get() != '\n')
        throw std::invalid_argument("invalid FINAL-05 save delimiter");
      std::string state(bytes, '\0');
      i.read(state.data(), static_cast<std::streamsize>(bytes));
      if (!i || static_cast<std::size_t>(i.gcount()) != bytes)
        throw std::invalid_argument("truncated FINAL-05 save section");
      if (i.get() != '\n')
        throw std::invalid_argument("invalid FINAL-05 save terminator");
      return state;
    };
    d.food = FoodServiceSystem::load(readFinal05Section("FINAL05_FOOD"));
    d.events = EventsSystem::load(readFinal05Section("FINAL05_EVENTS"));
    d.amenities = AmenitiesSystem::load(
        readFinal05Section("FINAL05_AMENITIES"));
    if (d.food.snapshot().elapsedSeconds != d.elapsed ||
        d.events.snapshot().elapsedSeconds != d.elapsed ||
        d.amenities.snapshot().elapsedSeconds != d.elapsed)
      throw std::invalid_argument("FINAL-05 clock does not match simulation");
  } else {
    d.food.setElapsedSeconds(d.elapsed);
    d.events.setElapsedSeconds(d.elapsed);
    d.amenities.setElapsedSeconds(d.elapsed);
  }

  bool hasConstructionSection = version >= 11;
  if (version == 10) {
    const auto sectionStart = i.tellg();
    std::string nextTag;
    i >> nextTag;
    hasConstructionSection = nextTag == "FINAL01_CONSTRUCTION";
    i.clear();
    i.seekg(sectionStart);
  }
  if (hasConstructionSection) {
    std::string constructionTag;
    std::size_t constructionBytes{};
    i >> constructionTag >> constructionBytes;
    if (!i || constructionTag != "FINAL01_CONSTRUCTION" ||
        constructionBytes > 16 * 1024 * 1024)
      throw std::invalid_argument("invalid FINAL-01 construction save section");
    if (i.get() != '\n')
      throw std::invalid_argument("invalid FINAL-01 construction delimiter");
    std::string constructionState(constructionBytes, '\0');
    i.read(constructionState.data(),
           static_cast<std::streamsize>(constructionBytes));
    if (!i || static_cast<std::size_t>(i.gcount()) != constructionBytes)
      throw std::invalid_argument("truncated FINAL-01 construction section");
    if (i.get() != '\n')
      throw std::invalid_argument("invalid FINAL-01 construction terminator");

    std::istringstream state{constructionState};
    auto readMaterials = [&](ConstructionMaterials &materials) {
      state >> materials.lumber >> materials.drywall >>
          materials.electrical >> materials.plumbing >> materials.hardware;
      return static_cast<bool>(state) && detail::validMaterials(materials);
    };
    std::size_t count{};
    state >> count;
    if (!state || count > 100000)
      throw std::invalid_argument("invalid FINAL-01 construction object count");
    d.construction.objects.resize(count);
    for (auto &object : d.construction.objects) {
      state >> object.id >> std::quoted(object.typeId) >>
          object.origin.floor >> object.origin.x >> object.origin.y >>
          object.width >> object.height >> object.rotationQuarterTurns >>
          object.blocksMovement;
      const auto *definition = detail::constructionDefinition(object.typeId);
      if (!state || object.id == 0 || object.id >= d.nextId || !definition ||
          !d.inside(object.origin) || object.width <= 0 || object.height <= 0 ||
          object.width !=
              ((detail::normalizedQuarterTurns(object.rotationQuarterTurns) %
                2)
                   ? definition->height
                   : definition->width) ||
          object.height !=
              ((detail::normalizedQuarterTurns(object.rotationQuarterTurns) %
                2)
                   ? definition->width
                   : definition->height))
        throw std::invalid_argument("invalid FINAL-01 construction object");
    }
    if (!readMaterials(d.construction.availableMaterials) ||
        !readMaterials(d.construction.reservedMaterials))
      throw std::invalid_argument("invalid FINAL-01 construction materials");

    state >> count;
    if (!state || count > 100000)
      throw std::invalid_argument("invalid FINAL-01 build-job count");
    d.construction.buildJobs.resize(count);
    for (auto &job : d.construction.buildJobs) {
      int jobState{};
      std::size_t placements{}, removals{};
      state >> job.id >> jobState >> job.reservedCashCents >>
          job.workSeconds >> job.materialsConsumed >> job.taskId >>
          std::quoted(job.blockedReason);
      if (!readMaterials(job.reservedMaterials))
        throw std::invalid_argument("invalid FINAL-01 reserved materials");
      state >> placements;
      if (!state || placements > 100000)
        throw std::invalid_argument("invalid FINAL-01 placement count");
      job.construction.placements.resize(placements);
      for (auto &placement : job.construction.placements) {
        state >> std::quoted(placement.typeId) >> placement.origin.floor >>
            placement.origin.x >> placement.origin.y >>
            placement.rotationQuarterTurns;
        if (!state || !detail::constructionDefinition(placement.typeId) ||
            !d.inside(placement.origin))
          throw std::invalid_argument("invalid FINAL-01 saved placement");
      }
      state >> removals;
      if (!state || removals > 100000)
        throw std::invalid_argument("invalid FINAL-01 removal count");
      job.construction.removeObjectIds.resize(removals);
      for (auto &id : job.construction.removeObjectIds)
        state >> id;
      if (!state || job.id == 0 || job.id >= d.nextId ||
          jobState < ei(BuildJobState::WaitingForMaterials) ||
          jobState > ei(BuildJobState::Cancelled) ||
          job.reservedCashCents < 0 || job.workSeconds <= 0 ||
          job.workSeconds > 7 * 86400)
        throw std::invalid_argument("invalid FINAL-01 build job");
      job.state = static_cast<BuildJobState>(jobState);
    }

    state >> count;
    if (!state || count > 100000)
      throw std::invalid_argument("invalid FINAL-01 utility-node count");
    d.buildingSystems.utilityNodes.resize(count);
    for (auto &node : d.buildingSystems.utilityNodes) {
      int kind{};
      state >> node.id >> kind >> node.roomId >> node.source >>
          node.capacity >> node.load;
      if (!state || node.id == 0 || node.id >= d.nextId ||
          kind < ei(UtilityKind::Power) || kind > ei(UtilityKind::Water) ||
          node.capacity < 0 || node.load < 0 || node.load > node.capacity)
        throw std::invalid_argument("invalid FINAL-01 utility node");
      node.kind = static_cast<UtilityKind>(kind);
    }

    state >> count;
    if (!state || count > 200000)
      throw std::invalid_argument("invalid FINAL-01 utility-edge count");
    d.buildingSystems.utilityEdges.resize(count);
    for (auto &edge : d.buildingSystems.utilityEdges) {
      state >> edge.from >> edge.to;
      if (!state || edge.from == 0 || edge.to == 0)
        throw std::invalid_argument("invalid FINAL-01 utility edge");
    }

    state >> count;
    if (!state || count > 100000)
      throw std::invalid_argument("invalid FINAL-01 room-system count");
    d.buildingSystems.rooms.resize(count);
    for (auto &room : d.buildingSystems.rooms) {
      state >> room.roomId >> room.powerConnected >> room.waterConnected >>
          room.egress >> room.accessible >> room.fireCovered >>
          room.securityCovered;
      if (!state || room.roomId == 0)
        throw std::invalid_argument("invalid FINAL-01 room system");
    }

    state >> count;
    if (!state || count > 10000)
      throw std::invalid_argument("invalid FINAL-01 elevator count");
    d.buildingSystems.elevators.resize(count);
    for (auto &elevator : d.buildingSystems.elevators) {
      int kind{}, elevatorState{};
      std::size_t requestCount{};
      state >> elevator.id >> kind >> elevator.minFloor >>
          elevator.maxFloor >> elevator.currentFloor >>
          elevator.targetFloor >> elevator.capacity >>
          elevator.travelSecondsPerFloor >> elevator.doorSeconds >>
          elevatorState >> elevator.phaseSecondsRemaining >>
          elevator.activeRequestId >> requestCount;
      if (!state || elevator.id == 0 || elevator.id >= d.nextId ||
          kind < ei(ElevatorKind::Passenger) ||
          kind > ei(ElevatorKind::Service) ||
          elevatorState < ei(ElevatorState::Idle) ||
          elevatorState > ei(ElevatorState::Alighting) ||
          elevator.minFloor < 0 || elevator.maxFloor >= d.floors ||
          elevator.minFloor > elevator.maxFloor ||
          elevator.currentFloor < elevator.minFloor ||
          elevator.currentFloor > elevator.maxFloor ||
          elevator.targetFloor < elevator.minFloor ||
          elevator.targetFloor > elevator.maxFloor ||
          elevator.capacity < 1 || elevator.capacity > 100 ||
          elevator.travelSecondsPerFloor < 1 ||
          elevator.travelSecondsPerFloor > 600 ||
          elevator.doorSeconds < 1 || elevator.doorSeconds > 120 ||
          elevator.phaseSecondsRemaining < 0 || requestCount > 100000)
        throw std::invalid_argument("invalid FINAL-01 elevator");
      elevator.kind = static_cast<ElevatorKind>(kind);
      elevator.state = static_cast<ElevatorState>(elevatorState);
      elevator.requests.resize(requestCount);
      for (auto &request : elevator.requests) {
        state >> request.id >> request.pickupFloor >>
            request.destinationFloor >> request.boarded;
        if (!state || request.id == 0 || request.id >= d.nextId ||
            request.pickupFloor < elevator.minFloor ||
            request.pickupFloor > elevator.maxFloor ||
            request.destinationFloor < elevator.minFloor ||
            request.destinationFloor > elevator.maxFloor)
          throw std::invalid_argument("invalid FINAL-01 elevator request");
      }
    }
    state >> std::ws;
    if (!state.eof())
      throw std::invalid_argument(
          "unexpected FINAL-01 construction trailing data");
    detail::refreshRoomUtilityFlags(d.buildingSystems);
  } else {
    for (const auto &room : d.rooms)
      d.initializeLegacyRoomSystems(room.id);
  }

  if (version >= 10) {
    std::string workforceTag;
    std::size_t workforceBytes{};
    i >> workforceTag >> workforceBytes;
    if (!i || workforceTag != "FINAL03_WORKFORCE" ||
        workforceBytes > 16 * 1024 * 1024)
      throw std::invalid_argument("invalid FINAL-03 workforce save section");
    if (i.get() != '\n')
      throw std::invalid_argument("invalid FINAL-03 workforce delimiter");
    std::string workforceState(workforceBytes, '\0');
    i.read(workforceState.data(),
           static_cast<std::streamsize>(workforceBytes));
    if (!i || static_cast<std::size_t>(i.gcount()) != workforceBytes)
      throw std::invalid_argument("truncated FINAL-03 workforce section");
    if (i.get() != '\n')
      throw std::invalid_argument("invalid FINAL-03 workforce terminator");

    std::istringstream workforce{workforceState};
    workforce >> d.onboardingCostCents >> d.staffBreakAfterMinutes >>
        d.staffBreakDurationMinutes >> d.missedBreakFatiguePerHour >>
        d.missedBreakMoralePerHour >> d.trainingSkillGain >>
        d.consumedApplicantDay >> d.staffOptimizerEnabled;
    if (!workforce || d.onboardingCostCents < 0 ||
        d.onboardingCostCents > 100000000 ||
        d.staffBreakAfterMinutes < 0 || d.staffBreakAfterMinutes > 100000 ||
        d.staffBreakDurationMinutes <= 0 ||
        d.staffBreakDurationMinutes > 24 * 60 ||
        !std::isfinite(d.missedBreakFatiguePerHour) ||
        d.missedBreakFatiguePerHour < 0 ||
        d.missedBreakFatiguePerHour > 1000 ||
        !std::isfinite(d.missedBreakMoralePerHour) ||
        d.missedBreakMoralePerHour < 0 ||
        d.missedBreakMoralePerHour > 1000 ||
        !std::isfinite(d.trainingSkillGain) || d.trainingSkillGain < 0 ||
        d.trainingSkillGain > 100 || d.consumedApplicantDay < -1)
      throw std::invalid_argument("invalid FINAL-03 workforce settings");

    std::size_t applicantCount{};
    workforce >> applicantCount;
    if (!workforce || applicantCount > 1000)
      throw std::invalid_argument("invalid FINAL-03 applicant count");
    d.consumedApplicantIds.resize(applicantCount);
    std::unordered_set<ApplicantId> applicantIds;
    for (auto &applicantId : d.consumedApplicantIds) {
      workforce >> applicantId;
      if (!workforce || applicantId == 0 ||
          !applicantIds.insert(applicantId).second)
        throw std::invalid_argument("invalid FINAL-03 applicant IDs");
    }

    std::size_t managerCount{};
    workforce >> managerCount;
    if (!workforce || managerCount > allDepartments().size())
      throw std::invalid_argument("invalid FINAL-03 manager count");
    d.managers.resize(managerCount);
    std::unordered_set<int> managedDepartments;
    for (auto &manager : d.managers) {
      int department{};
      workforce >> department >> manager.managerId;
      if (!workforce || department < ei(DepartmentId::FrontOffice) ||
          department > ei(DepartmentId::Engineering) ||
          manager.managerId == 0 ||
          !managedDepartments.insert(department).second)
        throw std::invalid_argument("invalid FINAL-03 manager assignment");
      manager.department = static_cast<DepartmentId>(department);
    }

    std::size_t workforcePersonCount{};
    workforce >> workforcePersonCount;
    if (!workforce || workforcePersonCount != d.people.size())
      throw std::invalid_argument("FINAL-03 people do not match simulation");
    std::unordered_set<EntityId> workforcePersonIds;
    for (std::size_t index = 0; index < workforcePersonCount; ++index) {
      EntityId id{};
      double reliability{}, morale{}, trainingProgress{};
      bool absent{}, onBreak{}, inTraining{}, breakTaskCreated{};
      int breakMinutesTakenToday{};
      std::int64_t shiftWorkedSeconds{}, shiftInstanceKey{};
      ApplicantId sourceApplicantId{};
      int contractRole{};
      std::int64_t contractWage{}, contractOnboarding{};
      int contractStart{}, contractEnd{};
      workforce >> id >> reliability >> morale >> absent >> onBreak >>
          inTraining >> breakMinutesTakenToday >> trainingProgress >>
          shiftWorkedSeconds >> shiftInstanceKey >> breakTaskCreated >>
          sourceApplicantId >> contractRole >> contractWage >>
          contractOnboarding >> contractStart >> contractEnd;
      auto person = std::find_if(
          d.people.begin(), d.people.end(),
          [&](const Person &candidate) { return candidate.id == id; });
      if (!workforce || person == d.people.end() ||
          !workforcePersonIds.insert(id).second ||
          !std::isfinite(reliability) || reliability < 0 || reliability > 100 ||
          !std::isfinite(morale) || morale < 0 || morale > 100 ||
          breakMinutesTakenToday < 0 || breakMinutesTakenToday > 24 * 60 ||
          !std::isfinite(trainingProgress) || trainingProgress < 0 ||
          trainingProgress > 100 || shiftWorkedSeconds < 0 ||
          shiftWorkedSeconds > 48 * 3600 ||
          contractRole < ei(StaffRole::Receptionist) ||
          contractRole > ei(StaffRole::Maintenance) ||
          contractWage < 0 || contractWage > 1000000 ||
          contractOnboarding < 0 || contractOnboarding > 100000000 ||
          contractStart < 0 || contractStart > 23 ||
          contractEnd < 0 || contractEnd > 23)
        throw std::invalid_argument("invalid FINAL-03 person state");
      person->reliability = reliability;
      person->morale = morale;
      person->absent = absent;
      person->onBreak = onBreak;
      person->inTraining = inTraining;
      person->breakMinutesTakenToday = breakMinutesTakenToday;
      person->trainingProgress = trainingProgress;
      person->shiftWorkedSeconds = shiftWorkedSeconds;
      person->shiftInstanceKey = shiftInstanceKey;
      person->breakTaskCreated = breakTaskCreated;
      person->contract = {sourceApplicantId,
                          static_cast<StaffRole>(contractRole),
                          contractWage, contractOnboarding,
                          contractStart, contractEnd};
    }

    std::size_t workforceTaskCount{};
    workforce >> workforceTaskCount;
    if (!workforce ||
        workforceTaskCount != d.tasks.size())
      throw std::invalid_argument("FINAL-03 tasks do not match simulation");
    std::unordered_set<EntityId> workforceTaskIds;
    for (std::size_t index = 0; index < workforceTaskCount; ++index) {
      EntityId id{};
      std::int64_t notBefore{};
      double skillGain{};
      workforce >> id >> notBefore >> skillGain;
      auto task = std::find_if(
          d.tasks.begin(), d.tasks.end(),
          [&](const Task &candidate) { return candidate.id == id; });
      if (!workforce || task == d.tasks.end() ||
          !workforceTaskIds.insert(id).second || notBefore < 0 ||
          !std::isfinite(skillGain) || skillGain < 0 || skillGain > 100)
        throw std::invalid_argument("invalid FINAL-03 task state");
      task->notBeforeSecond = notBefore;
      task->trainingSkillGain = skillGain;
    }
    workforce >> std::ws;
    if (!workforce.eof())
      throw std::invalid_argument("unexpected FINAL-03 workforce trailing data");
  } else {
    for (auto &person : d.people)
      if (person.kind != PersonKind::Guest) {
        person.reliability = 100.0;
        person.morale = 100.0;
        person.absent = false;
        person.onBreak = false;
        person.inTraining = false;
        person.breakMinutesTakenToday = 0;
        person.trainingProgress = 0;
        person.shiftWorkedSeconds = 0;
        person.shiftInstanceKey =
            std::numeric_limits<std::int64_t>::min();
        person.breakTaskCreated = false;
        person.contract = {0, staffRole(person.kind), person.hourlyWageCents, 0,
                           person.shiftStartHour, person.shiftEndHour};
      }
  }

  if (version >= 12) {
    std::string psychologyTag;
    std::size_t psychologyBytes{};
    i >> psychologyTag >> psychologyBytes;
    if (!i || psychologyTag != "FINAL02_PSYCHOLOGY" ||
        psychologyBytes > 32 * 1024 * 1024)
      throw std::invalid_argument("invalid FINAL-02 psychology save section");
    if (i.get() != '\n')
      throw std::invalid_argument("invalid FINAL-02 psychology delimiter");
    std::string psychologyState(psychologyBytes, '\0');
    i.read(psychologyState.data(),
           static_cast<std::streamsize>(psychologyBytes));
    if (!i || static_cast<std::size_t>(i.gcount()) != psychologyBytes)
      throw std::invalid_argument("truncated FINAL-02 psychology section");
    if (i.get() != '\n')
      throw std::invalid_argument("invalid FINAL-02 psychology terminator");

    std::istringstream psychology{psychologyState};
    std::size_t psychologyCount{};
    psychology >> psychologyCount;
    const std::size_t expectedPsychologyCount =
        d.reservations.size() + d.completedReservationHistory.size();
    if (!psychology || psychologyCount != expectedPsychologyCount ||
        psychologyCount > 100000)
      throw std::invalid_argument("FINAL-02 guests do not match simulation");

    std::unordered_set<EntityId> psychologyIds;
    for (std::size_t index = 0; index < psychologyCount; ++index) {
      EntityId guestId{};
      GuestProfileView profile;
      std::string psychologyArchive;
      std::string groupArchive;
      psychology >> guestId;
      if (!psychology || !readGuestProfile(psychology, profile))
        throw std::invalid_argument("invalid FINAL-02 guest profile");
      psychology >> std::quoted(psychologyArchive) >> std::quoted(groupArchive);
      if (!psychology || guestId == 0 ||
          !psychologyIds.insert(guestId).second)
        throw std::invalid_argument("invalid FINAL-02 guest identity");

      Reservation *reservation = nullptr;
      for (auto &candidate : d.reservations)
        if (candidate.id == guestId) {
          reservation = &candidate;
          break;
        }
      if (!reservation)
        for (auto &candidate : d.completedReservationHistory)
          if (candidate.id == guestId) {
            reservation = &candidate;
            break;
          }
      if (!reservation)
        throw std::invalid_argument(
            "FINAL-02 psychology references missing guest");

      if (!psychologyArchive.empty()) {
        const auto restored =
            detail::deserializeGuestPsychology(psychologyArchive);
        if (restored.guestId != guestId ||
            !sameGuestProfile(restored.profile, profile))
          throw std::invalid_argument(
              "FINAL-02 psychology archive identity mismatch");
      }
      if (!groupArchive.empty()) {
        const auto group = detail::deserializeGuestGroup(groupArchive);
        if (std::find(group.members.begin(), group.members.end(), guestId) ==
            group.members.end())
          throw std::invalid_argument(
              "FINAL-02 group archive omits owning guest");
      }
      reservation->profile = profile;
      reservation->psychologyArchive = std::move(psychologyArchive);
      reservation->guestGroupArchive = std::move(groupArchive);
      for (auto &person : d.people)
        if (person.kind == PersonKind::Guest &&
            person.reservation == reservation->id) {
          person.profile = reservation->profile;
          person.queueToleranceSeconds =
              queueToleranceFor(reservation->profile);
        }
    }
    psychology >> std::ws;
    if (!psychology.eof())
      throw std::invalid_argument(
          "unexpected FINAL-02 psychology trailing data");
    try {
      (void)s.guestGroupsSnapshot();
    } catch (const std::exception &) {
      throw std::invalid_argument("invalid FINAL-02 guest group state");
    }
  }

  if (version >= 13) {
    std::string checkInTag;
    std::size_t checkInBytes{};
    i >> checkInTag >> checkInBytes;
    if (!i || checkInTag != "RESERVATION_CHECKIN_STATE" ||
        checkInBytes > 8 * 1024 * 1024)
      throw std::invalid_argument("invalid reservation check-in save section");
    if (i.get() != '\n')
      throw std::invalid_argument("invalid reservation check-in delimiter");
    std::string checkInStateData(checkInBytes, '\0');
    i.read(checkInStateData.data(), static_cast<std::streamsize>(checkInBytes));
    if (!i || static_cast<std::size_t>(i.gcount()) != checkInBytes)
      throw std::invalid_argument("truncated reservation check-in section");
    if (i.get() != '\n')
      throw std::invalid_argument("invalid reservation check-in terminator");

    std::istringstream checkInState{checkInStateData};
    std::size_t checkInCount{};
    checkInState >> checkInCount;
    const std::size_t expectedCheckInCount =
        d.reservations.size() + d.completedReservationHistory.size();
    if (!checkInState || checkInCount != expectedCheckInCount ||
        checkInCount > 100000)
      throw std::invalid_argument("reservation check-in count mismatch");

    std::unordered_set<EntityId> checkInIds;
    for (std::size_t index = 0; index < checkInCount; ++index) {
      EntityId reservationId{};
      std::int64_t travelSeconds{};
      int waitSeconds{};
      bool walked{};
      checkInState >> reservationId >> travelSeconds >> waitSeconds >> walked;
      if (!checkInState || reservationId == 0 || travelSeconds < 0 ||
          waitSeconds < 0 || !checkInIds.insert(reservationId).second)
        throw std::invalid_argument("invalid reservation check-in state");

      Reservation *reservation = nullptr;
      for (auto &candidate : d.reservations)
        if (candidate.id == reservationId) {
          reservation = &candidate;
          break;
        }
      if (!reservation)
        for (auto &candidate : d.completedReservationHistory)
          if (candidate.id == reservationId) {
            reservation = &candidate;
            break;
          }
      if (!reservation)
        throw std::invalid_argument(
            "reservation check-in state references missing reservation");
      reservation->checkInTravelSeconds = travelSeconds;
      reservation->checkInWaitSeconds = waitSeconds;
      reservation->walkedRelocated = walked;
    }
    checkInState >> std::ws;
    if (!checkInState.eof())
      throw std::invalid_argument(
          "unexpected reservation check-in trailing data");
  }

  if (version >= 14) {
    std::istringstream stays{readSaveSection(i, "GUEST_STAYS")};
    std::size_t count{};
    stays >> d.economy.guestCompensationCents >> count;
    if (!stays || d.economy.guestCompensationCents < 0 ||
        count != d.reservations.size())
      throw std::invalid_argument("saved stays do not match simulation");
    std::int64_t compensation = 0;
    for (auto &reservation : d.reservations) {
      EntityId id{};
      stays >> id >> reservation.partySize >> reservation.compensationCents >>
          reservation.lastNoiseNight;
      if (!stays || id != reservation.id || reservation.partySize < 1 ||
          reservation.partySize > 4 || reservation.compensationCents < 0 ||
          reservation.compensationCents >
              reservation.nightlyRateCents *
                  (reservation.departureDay - reservation.arrivalDay) ||
          reservation.lastNoiseNight < -1)
        throw std::invalid_argument("invalid saved stay");
      compensation += reservation.compensationCents;
    }
    if (compensation != d.economy.guestCompensationCents)
      throw std::invalid_argument("saved guest compensation does not add up");
    stays >> count;
    if (!stays || count > d.people.size())
      throw std::invalid_argument("invalid saved companion count");
    std::unordered_map<EntityId, Person *> guestsById;
    for (auto &person : d.people)
      if (person.kind == PersonKind::Guest)
        guestsById.emplace(person.id, &person);
    for (std::size_t index = 0; index < count; ++index) {
      EntityId id{};
      int partyIndex{};
      stays >> id >> partyIndex;
      const auto guest = guestsById.find(id);
      if (!stays || guest == guestsById.end() || partyIndex < 1 ||
          partyIndex > 3 || guest->second->partyIndex != 0)
        throw std::invalid_argument("invalid saved companion");
      guest->second->partyIndex = partyIndex;
    }
    stays >> std::ws;
    if (!stays.eof())
      throw std::invalid_argument("unexpected saved stay data");
  }

  if (version >= 14) {
    std::istringstream topology{readSaveSection(i, "ROOM_TOPOLOGY")};
    const auto readEdges = [&] {
      std::size_t count{};
      topology >> count;
      if (!topology || count > 1000000)
        throw std::invalid_argument("invalid saved wall count");
      std::vector<ConstructionEdgeView> edges(count);
      for (auto &[edge, kind] : edges) {
        int axis{}, edgeKind{};
        topology >> edge.floor >> edge.x >> edge.y >> axis >> edgeKind;
        edge.axis = static_cast<EdgeAxis>(axis);
        if (!topology || edgeKind < ei(EdgeKind::Open) ||
            edgeKind > ei(EdgeKind::Door) || !d.edges.valid(edge))
          throw std::invalid_argument("invalid saved wall");
        kind = static_cast<EdgeKind>(edgeKind);
      }
      return edges;
    };
    for (const auto &[edge, kind] : readEdges()) {
      if (kind == EdgeKind::Open || d.edges.at(edge) != EdgeKind::Open)
        throw std::invalid_argument("invalid saved wall");
      d.edges.set(edge, kind);
    }
    for (auto &job : d.construction.buildJobs)
      job.construction.edges = readEdges();
    std::size_t count{};
    topology >> count;
    if (!topology || count > d.rooms.size())
      throw std::invalid_argument("invalid saved enclosed-room count");
    for (std::size_t index = 0; index < count; ++index) {
      EntityId id{};
      Position tile;
      topology >> id >> tile.x >> tile.y;
      const auto room =
          std::find_if(d.rooms.begin(), d.rooms.end(),
                       [&](const Room &candidate) { return candidate.id == id; });
      if (!topology || room == d.rooms.end() || !room->prefab)
        throw std::invalid_argument("invalid saved enclosed room");
      tile.floor = room->floor;
      if (!d.inside(tile))
        throw std::invalid_argument("invalid saved enclosed room");
      room->prefab = false;
      room->tiles = {tile};
    }
    topology >> std::ws;
    if (!topology.eof())
      throw std::invalid_argument("unexpected saved wall data");
  } else {
    // Furniture never got in the way before version 14, so people may be
    // standing inside it. Leave those layouts working as they did.
    for (auto &object : d.construction.objects)
      object.blocksMovement = false;
  }

  if (!i)
    throw std::invalid_argument("corrupt simulation save");
  i >> std::ws;
  if (!i.eof())
    throw std::invalid_argument("unexpected trailing save data");

  std::unordered_set<EntityId> entityIds;
  auto addEntityId = [&](EntityId id) {
    if (id == 0 || id >= d.nextId || !entityIds.insert(id).second)
      throw std::invalid_argument("invalid saved entity IDs");
  };
  std::unordered_map<EntityId, const Room *> roomById;
  std::unordered_map<EntityId, const Person *> personById;
  std::unordered_map<EntityId, const Reservation *> reservationById;
  std::unordered_map<EntityId, const Task *> taskById;

  for (const auto &object : d.construction.objects)
    for (const auto cell : detail::constructionFootprint(object))
      if (!d.inside(cell))
        throw std::invalid_argument("saved furniture is outside the property");
  for (auto &room : d.rooms)
    if (room.prefab) {
      if (room.width < 3 || room.height < 3)
        throw std::invalid_argument("invalid saved room");
      room.capacity = Impl::prefabCapacity(room.beds);
    }
  if (version >= 14) {
    // Enclosed rooms are worked out again from the walls and must come out
    // exactly as they were saved.
    auto plan = d.currentPlan();
    Impl::refreshObstacles(plan);
    d.planRooms(plan);
    if (!plan.removed.empty() || plan.rooms.size() != d.rooms.size())
      throw std::invalid_argument("saved rooms do not match the walls");
    for (std::size_t index = 0; index < d.rooms.size(); ++index) {
      const auto &saved = d.rooms[index];
      const auto &found = plan.rooms[index];
      if (saved.id != found.id || saved.status != found.status ||
          !same(saved.door, found.door) || saved.x != found.x ||
          saved.y != found.y || saved.width != found.width ||
          saved.height != found.height || saved.beds != found.beds ||
          saved.baths != found.baths || saved.reachable != found.reachable)
        throw std::invalid_argument("saved rooms do not match the walls");
    }
    d.obstacles = std::move(plan.layout.obstacles);
    d.rooms = std::move(plan.rooms);
  }

  const auto entrance = d.entrance();
  const auto reachable = d.reachableFrom(entrance);
  std::vector<bool> claimedRoomTiles(d.map.size(), false);
  for (const auto &room : d.rooms) {
    addEntityId(room.id);
    roomById.emplace(room.id, &room);
    if (room.floor != room.door.floor ||
        (room.prefab && d.map[d.index(room.door)] != TileKind::Door) ||
        room.cleanliness < 0 ||
        room.cleanliness > 100 || room.condition < 0 || room.condition > 100 ||
        (room.closed && room.status != RoomStatus::OutOfOrder))
      throw std::invalid_argument("invalid saved room state");

    if (room.prefab) {
      const auto bounds =
          d.roomFootprintBounds(room.floor, room.x, room.y, room.width, room.height);
      if (!bounds)
        throw std::invalid_argument("invalid saved room footprint");
      for (int y = bounds->top; y < bounds->bottomExclusive; ++y)
        for (int x = bounds->left; x < bounds->rightExclusive; ++x) {
          const auto tileIndex =
              static_cast<std::size_t>(d.index({room.floor, x, y}));
          if (claimedRoomTiles[tileIndex])
            throw std::invalid_argument("overlapping saved room footprints");
          if (d.map[tileIndex] == TileKind::Empty)
            throw std::invalid_argument("saved room footprint contains empty tile");
          claimedRoomTiles[tileIndex] = true;
        }
    }

    const bool actualReachable =
        d.inside(room.door) &&
        reachable[static_cast<std::size_t>(d.index(room.door))] &&
        !same(entrance, room.door);
    if (room.reachable != actualReachable)
      throw std::invalid_argument("saved room reachability does not match map");
  }
  for (const auto &person : d.people) {
    addEntityId(person.id);
    personById.emplace(person.id, &person);
  }
  for (const auto &reservation : d.reservations) {
    addEntityId(reservation.id);
    reservationById.emplace(reservation.id, &reservation);
  }
  for (const auto &task : d.tasks) {
    addEntityId(task.id);
    taskById.emplace(task.id, &task);
  }
  for (const auto &order : d.orders)
    addEntityId(order.id);

  std::unordered_map<EntityId, int> guestsByReservation;
  // Bit per party position: exactly one guest may hold each.
  std::unordered_map<EntityId, unsigned> partyPositions;
  for (const auto &person : d.people) {
    if (person.kind == PersonKind::Guest) {
      if (!reservationById.contains(person.reservation) || person.task != 0)
        throw std::invalid_argument("invalid saved guest references");
      ++guestsByReservation[person.reservation];
      const unsigned position = 1u << person.partyIndex;
      auto &taken = partyPositions[person.reservation];
      if (person.partyIndex >=
              reservationById.at(person.reservation)->partySize ||
          (taken & position))
        throw std::invalid_argument("invalid saved party");
      taken |= position;
      if (person.state == PersonState::CheckedOut &&
          !reservationById.at(person.reservation)->completed)
        throw std::invalid_argument("invalid saved guest lifecycle");
    } else {
      if (person.reservation != 0)
        throw std::invalid_argument("invalid saved employee references");
      if (person.task != 0) {
        const auto task = taskById.find(person.task);
        if (task == taskById.end() || task->second->employeeId != person.id ||
            task->second->status == TaskStatus::Completed)
          throw std::invalid_argument("invalid saved employee task");
      }
    }
  }
  for (const auto &reservation : d.reservations) {
    const auto room = roomById.find(reservation.roomId);
    if ((!reservation.completed && room == roomById.end()) ||
        (reservation.checkedIn && !reservation.arrived) ||
        (reservation.checkoutStarted && !reservation.checkedIn) ||
        (reservation.completed && !reservation.checkoutStarted &&
         !reservation.walkedRelocated) ||
        (reservation.walkedRelocated &&
         (reservation.checkedIn || reservation.checkoutStarted ||
          !reservation.completed)) ||
        (!reservation.completed &&
         guestsByReservation[reservation.id] != 
             (reservation.arrived ? reservation.partySize : 0)) ||
        (reservation.completed && 
         guestsByReservation[reservation.id] > reservation.partySize))
      throw std::invalid_argument("invalid saved reservation references");
    if (!reservation.checkoutStarted && !reservation.completed &&
        (room->second->reservationId != reservation.id ||
         (version >= 14 && reservation.partySize > room->second->capacity)))
      throw std::invalid_argument("invalid saved room assignment");
  }
  for (const auto &room : d.rooms) {
    if (room.reservationId != 0) {
      const auto reservation = reservationById.find(room.reservationId);
      if (reservation == reservationById.end() ||
          reservation->second->roomId != room.id ||
          reservation->second->checkoutStarted ||
          reservation->second->completed)
        throw std::invalid_argument("invalid saved room reservation");
    }
    if ((room.status == RoomStatus::Reserved ||
         room.status == RoomStatus::Occupied) != (room.reservationId != 0))
      throw std::invalid_argument("invalid saved room occupancy");
  }
  for (const auto &task : d.tasks) {
    const bool active = task.status != TaskStatus::Completed;
    const bool guestTask =
        task.kind == TaskKind::CheckIn || task.kind == TaskKind::CheckOut;
    if (active &&
        ((guestTask && !personById.contains(task.targetId)) ||
         ((task.kind == TaskKind::Turnover || task.kind == TaskKind::Repair) &&
          !roomById.contains(task.targetId))))
      throw std::invalid_argument("invalid saved task target");
    if (task.status == TaskStatus::Traveling ||
        task.status == TaskStatus::Working) {
      const auto employee = personById.find(task.employeeId);
      if (employee == personById.end() ||
          employee->second->kind == PersonKind::Guest ||
          employee->second->task != task.id)
        throw std::invalid_argument("invalid saved task employee");
    } else if (active && task.employeeId != 0) {
      throw std::invalid_argument("invalid saved unassigned task");
    }
  }
  for (const auto &review : d.reviews) {
    const auto reservation = reservationById.find(review.reservationId);
    if (reservation == reservationById.end() || !reservation->second->completed)
      throw std::invalid_argument("invalid saved review reference");
  }
  d.rebuildEntityIndexes();
  if (version < 14) {
    // Older hotels may already have closed-off areas. They become rooms the
    // player can finish.
    auto plan = d.currentPlan();
    d.planRooms(plan);
    d.commitLayout(std::move(plan));
  }
  d.compactTransientState();
  return s;
}

} // namespace hh::game
