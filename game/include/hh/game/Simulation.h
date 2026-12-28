#pragma once

#include "hh/game/Amenities.h"
#include "hh/game/Events.h"
#include "hh/game/FoodService.h"
#include "hh/game/ServiceLogistics.h"
#include "hh/game/Departments.h"
#include "hh/game/StaffOptimization.h"
#include "hh/game/Workforce.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace hh::game {

using EntityId = std::uint64_t;

struct ConstructionCommand;
struct ConstructionPreview;
struct ConstructionResult;
struct ConstructionMaterials;
struct BuildPlan;
struct BuildQueueResult;
struct ConstructionSnapshot;
enum class UtilityKind;
enum class InfrastructureKind;
enum class ElevatorKind;
struct BuildingSystemsSnapshot;
struct RoomSaleValidation;
struct ElevatorSpec;
struct GuestPsychologySnapshot;
struct GuestOpportunitySnapshot;
struct GoalSelection;
struct GuestGroup;
struct SatisfactionBreakdown;
struct ExperienceEvent;
enum class GuestRecoveryOption;

struct Position {
  int floor{};
  int x{};
  int y{};
  bool operator==(const Position &) const = default;
};
enum class TileKind {
  Empty,
  Floor,
  Wall,
  Door,
  Entrance,
  FrontDesk,
  SupplyCloset,
  Stairs,
  Bathroom,
  StaffRoom,
  Lobby
};
enum class RoomStatus {
  Incomplete,
  VacantReady,
  Reserved,
  Occupied,
  VacantDirty,
  Cleaning,
  OutOfOrder
};
enum class PersonKind { Guest, Receptionist, Housekeeper, Maintenance };
enum class GuestArchetype {
  BudgetLeisure,
  Backpacker,
  BusinessTraveler,
  ExecutiveBusiness,
  CoupleLeisure,
  FamilyLeisure,
  LuxuryLeisure,
  ConferenceDelegate,
  GroupTourTraveler,
  AirportTransitTraveler,
  WellnessTraveler,
  VipCelebrity,
  CriticReviewer,
  DigitalNomad,
  BleisureTraveler,
  ExtendedStayGuest,
  AirlineCrew,
  WeddingGuest,
  StaycationGuest,
  SportsTeamTraveler
};
enum class GuestTrait : std::uint8_t {
  Patient,
  Impatient,
  Neat,
  Messy,
  LightSleeper,
  HeavySleeper,
  Foodie,
  Workaholic,
  Social,
  Private,
  Frugal,
  StatusConscious,
  FitnessFocused,
  EarlyRiser,
  NightOwl,
  ComplaintProne,
  Forgiving
};
constexpr std::uint32_t guestTraitFlag(GuestTrait trait) noexcept {
  return std::uint32_t{1} << static_cast<std::uint8_t>(trait);
}

struct GuestDemandEnvironment {
  // 10,000 is neutral. Values above/below represent market peak/trough.
  int seasonMultiplierBasisPoints{10000};
  // -1 is neutral/unknown; otherwise 0..100 follows FINAL-06 locationScore.
  int locationScore{-1};
  // FINAL-06 competitive capture projected onto the physical guest
  // archetypes. 10,000 means no competitive dilution; 0 suppresses bookings
  // for that archetype. The bridge derives this array from the market model.
  std::array<int, 20> archetypeMarketCaptureBasisPoints{
      10000, 10000, 10000, 10000, 10000,
      10000, 10000, 10000, 10000, 10000,
      10000, 10000, 10000, 10000, 10000,
      10000, 10000, 10000, 10000, 10000};
  bool operator==(const GuestDemandEnvironment &) const = default;
};

enum class PersonState {
  OffDuty,
  Idle,
  Traveling,
  Working,
  Waiting,
  Sleeping,
  CheckedOut
};
enum class TaskKind {
  CheckIn,
  Turnover,
  Restock,
  Repair,
  CheckOut,
  Build,
  Break,
  Training
};
enum class TaskStatus { Ready, Traveling, Working, Blocked, Completed };

struct TileView {
  Position position;
  TileKind kind{TileKind::Empty};
};
struct RoomView {
  EntityId id{};
  std::string name;
  Position door;
  RoomStatus status{RoomStatus::Incomplete};
  int floor{};
  int x{};
  int y{};
  int width{};
  int height{};
  int beds{};
  int baths{};
  double cleanliness{};
  double condition{};
  std::int64_t nightlyRateCents{};
  double nightlyRate{};
  EntityId reservationId{};
  bool reachable{};
  bool closed{};
  // A prefab fills its rectangle and has built-in furniture. Other rooms are
  // whatever walls and doors enclose; their rectangle is only a bounding box.
  bool prefab{true};
  // How many guests the beds sleep.
  int capacity{};
  // Tiles of an enclosed room in y, x order; empty for a prefab.
  std::vector<Position> tiles;
  // Why an enclosed room cannot be sold yet; empty when it is complete.
  std::vector<std::string> diagnostics;
};
struct GuestProfileView {
  GuestArchetype archetype{GuestArchetype::BudgetLeisure};
  std::int64_t budgetPerNightCents{16000};
  double priceSensitivity{0.5};
  double serviceSensitivity{0.5};
  double cleanlinessSensitivity{0.5};
  double noiseSensitivity{0.5};
  double privacySensitivity{0.5};
  double safetySensitivity{0.5};
  double comfortSensitivity{0.5};
  double foodSensitivity{0.5};
  double patience{0.5};
  std::uint32_t traitFlags{};
  bool operator==(const GuestProfileView &) const = default;
};
struct PersonView {
  EntityId id{};
  std::string name;
  PersonKind kind{PersonKind::Guest};
  PersonState state{PersonState::Idle};
  Position position;
  Position destination;
  double fatigue{};
  double satisfaction{};
  double hunger{};
  double rest{};
  double patience{};
  double skill{};
  std::int64_t hourlyWageCents{};
  int shiftStartHour{};
  int shiftEndHour{};
  std::int64_t travelSeconds{};
  int queueWaitSeconds{};
  int queueToleranceSeconds{};
  EntityId reservationId{};
  GuestProfileView profile;
  std::string goal;
  bool onShift{};
  double reliability{100.0};
  double morale{100.0};
  bool absent{};
  bool onBreak{};
  bool inTraining{};
  int breakMinutesTakenToday{};
  double trainingProgress{};
  EmployeeContract contract;
  // 0 is the guest who books, queues and speaks for the party.
  int partyIndex{};
};
struct ReservationView {
  EntityId id{};
  std::string guestName;
  EntityId roomId{};
  int arrivalDay{};
  int departureDay{};
  std::int64_t nightlyRateCents{};
  double nightlyRate{};
  double satisfaction{70};
  std::int64_t checkInTravelSeconds{};
  int checkInWaitSeconds{};
  bool checkedIn{};
  bool checkoutStarted{};
  bool completed{};
  bool walkedRelocated{};
  GuestProfileView profile;
  std::string psychologyArchive;
  std::string guestGroupArchive;
  int partySize{1};
  // Refunds and treats already given for this stay.
  std::int64_t compensationCents{};
};
struct TaskView {
  EntityId id{};
  TaskKind kind{TaskKind::Turnover};
  TaskStatus status{TaskStatus::Ready};
  EntityId targetId{};
  EntityId employeeId{};
  Position target;
  double workRemainingSeconds{};
  std::string blockedReason;
  std::int64_t notBeforeSecond{};
};
struct ReviewView {
  EntityId reservationId{};
  int day{};
  double score{};
  std::string text;
};
struct InventoryView {
  int linen{};
  int towels{};
  int amenities{};
  int chemicals{};
  int parts{};
};
struct SupplyOrderView {
  EntityId id{};
  InventoryView items;
  int etaDay{};
  bool delivered{};
};
struct EconomyView {
  std::int64_t cashCents{};
  std::int64_t revenueCents{};
  std::int64_t payrollCents{};
  std::int64_t supplyCostCents{};
  std::int64_t constructionCostCents{};
  std::int64_t utilityCostCents{};
  std::int64_t guestCompensationCents{};
  double occupancy{};
  double reputation{};
  int completedStays{};
  int stars{};
  bool distressed{};
};
struct SimulationView {
  std::int64_t elapsedSeconds{};
  int day{};
  int hour{};
  int width{};
  int height{};
  int floors{};
  std::vector<TileView> tiles;
  std::vector<RoomView> rooms;
  std::vector<PersonView> people;
  std::vector<ReservationView> reservations;
  std::vector<TaskView> tasks;
  std::vector<ReviewView> reviews;
  InventoryView inventory;
  EconomyView economy;
  std::vector<SupplyOrderView> supplyOrders;
  std::vector<DepartmentView> departments;
};

struct RoomBlueprint {
  std::string name;
  int floor{};
  int x{};
  int y{};
  int width{};
  int height{};
  Position door;
  int beds{1};
  int baths{1};
  double nightlyRate{120.0};
};
struct StaffHire {
  std::string name;
  PersonKind role{PersonKind::Housekeeper};
  int shiftStartHour{6};
  int shiftEndHour{14};
  double hourlyWage{18.0};
};
struct SupplyOrder {
  int linen{};
  int towels{};
  int amenities{};
  int chemicals{};
  int parts{};
};
struct CommandResult {
  bool ok{};
  std::string message;
  EntityId id{};
  explicit operator bool() const noexcept { return ok; }
};

class Simulation {
public:
  explicit Simulation(std::uint64_t seed = 1, int width = 32, int height = 20,
                      int floors = 1);
  ~Simulation();
  Simulation(Simulation &&) noexcept;
  Simulation &operator=(Simulation &&) noexcept;
  Simulation(const Simulation &);
  Simulation &operator=(const Simulation &);

  static Simulation tutorial(std::uint64_t seed = 1);
  [[nodiscard]] CommandResult previewBuildTile(Position, TileKind) const;
  [[nodiscard]] CommandResult
  previewBuildFurnishedRoom(const RoomBlueprint &) const;
  CommandResult buildTile(Position, TileKind);
  CommandResult buildFurnishedRoom(const RoomBlueprint &);
  CommandResult hireStaff(const StaffHire &);
  [[nodiscard]] std::vector<Applicant> applicants() const;
  HireResult hireApplicant(ApplicantId applicantId);
  CommandResult fireStaff(EntityId employeeId);
  CommandResult setStaffShift(EntityId employeeId, int startHour, int endHour);
  CommandResult scheduleTraining(EntityId employeeId,
                                 std::int64_t startSecond,
                                 int durationMinutes = 60);
  CommandResult assignDepartmentManager(DepartmentId department,
                                        EntityId employeeId);
  [[nodiscard]] std::vector<DepartmentView> departments() const;
  [[nodiscard]] DepartmentForecast departmentForecast(DepartmentId department,
                                                      SimDay day) const;
  CommandResult setRoomRate(EntityId roomId, double rate);
  CommandResult requestClean(EntityId roomId);
  CommandResult requestRepair(EntityId roomId);
  CommandResult closeRoom(EntityId roomId, bool closed);
  CommandResult removeRoom(EntityId roomId);
  CommandResult orderSupplies(const SupplyOrder &);
  CommandResult loadDefinitions(std::string_view jsonText);
  // External market context is derived from FINAL-06 in the integrated game.
  // It affects future guest composition only and is not a second demand authority.
  void setGuestDemandEnvironment(const GuestDemandEnvironment &environment);
  [[nodiscard]] GuestDemandEnvironment guestDemandEnvironment() const noexcept;
  void setStaffOptimizerEnabled(bool enabled);

  [[nodiscard]] ConstructionPreview
  previewConstruction(const ConstructionCommand &) const;
  ConstructionResult executeConstruction(const ConstructionCommand &);
  BuildQueueResult queueBuild(const BuildPlan &);
  CommandResult cancelBuild(EntityId jobId);
  CommandResult addConstructionMaterials(const ConstructionMaterials &);
  [[nodiscard]] ConstructionSnapshot constructionSnapshot() const;

  CommandResult setRoomUtility(EntityId roomId, UtilityKind kind,
                               bool connected);
  CommandResult setRoomInfrastructure(EntityId roomId,
                                      InfrastructureKind kind, bool installed);
  [[nodiscard]] RoomSaleValidation validateRoomForSale(EntityId roomId) const;
  CommandResult installElevator(const ElevatorSpec &);
  CommandResult requestElevator(EntityId elevatorId, int pickupFloor,
                                int destinationFloor);
  CommandResult requestElevator(ElevatorKind kind, int pickupFloor,
                                int destinationFloor);
  [[nodiscard]] BuildingSystemsSnapshot buildingSystemsSnapshot() const;

  [[nodiscard]] GuestPsychologySnapshot guestPsychology(EntityId guestId) const;
  [[nodiscard]] GoalSelection
  chooseGuestGoal(EntityId guestId,
                  const GuestOpportunitySnapshot &opportunities) const;
  CommandResult createGuestGroup(const GuestGroup &specification);
  [[nodiscard]] std::vector<GuestGroup> guestGroupsSnapshot() const;
  [[nodiscard]] SatisfactionBreakdown
  finalizeStaySatisfaction(EntityId guestId) const;
  CommandResult recordGuestExperience(EntityId guestId,
                                      const ExperienceEvent &event);
  // Makes up for one open complaint of a guest who is still staying. The index
  // is the complaint's position in guestPsychology(guestId).complaints.
  CommandResult resolveGuestComplaint(EntityId guestId,
                                      std::size_t complaintIndex,
                                      GuestRecoveryOption option);
  // Empty when the option can be used now, otherwise why it cannot.
  [[nodiscard]] std::string
  guestRecoveryUnavailableReason(EntityId guestId, std::size_t complaintIndex,
                                 GuestRecoveryOption option) const;

  [[nodiscard]] LogisticsSnapshot logisticsSnapshot(bool includeHistory = true) const;
  [[nodiscard]] HousekeepingSnapshot housekeepingSnapshot(bool includeHistory = true) const;
  [[nodiscard]] EngineeringSnapshot engineeringSnapshot(bool includeHistory = true) const;
  [[nodiscard]] TaskId requestRoomTurn(RoomId roomId);
  [[nodiscard]] LaundryBatchId requestLaundryBatch(int quantity);
  [[nodiscard]] WorkOrderId createWorkOrder(AssetId assetId, WorkOrderType type);
  [[nodiscard]] RoomServiceOrderId placeRoomServiceOrder(
      GuestId guestId, const RoomServiceOrder &order);
  [[nodiscard]] bool markRoomServiceProductionReady(RoomServiceOrderId orderId);
  [[nodiscard]] bool requestRoomServiceTrayPickup(RoomServiceOrderId orderId);

  [[nodiscard]] FoodOrderId createFoodOrder(GuestId guestId,
                                            const MenuOrder &order);
  [[nodiscard]] EventQuote quoteEvent(const EventRequest &request) const;
  [[nodiscard]] EventBookingId confirmEvent(const EventRequest &request);
  [[nodiscard]] AmenityReservationResult reserveAmenity(
      GuestId guestId, const AmenityRequest &request);
  [[nodiscard]] FoodServiceSnapshot foodServiceSnapshot(bool includeHistory = true) const;
  [[nodiscard]] EventsSnapshot eventsSnapshot(bool includeHistory = true) const;
  [[nodiscard]] AmenitiesSnapshot amenitiesSnapshot(bool includeHistory = true) const;

  [[nodiscard]] OptimizerSnapshot
  buildOptimizerSnapshot(std::int64_t horizonSeconds = 24 * 60 * 60) const;
  [[nodiscard]] PlanValidation
  validatePlan(const OptimizerSnapshot &snapshot,
               const AssignmentPlan &plan) const;

  void step(double seconds);

  [[nodiscard]] SimulationView view() const;
  [[nodiscard]] SimulationView view(bool includeCompletedReservationHistory) const;
  [[nodiscard]] bool isReachable(Position from, Position to) const;
  [[nodiscard]] std::string save() const;
  static Simulation load(std::string_view data);

private:
  static Simulation loadSave(std::string_view data);
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace hh::game
