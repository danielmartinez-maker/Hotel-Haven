#include "hh/game/Simulation.h"
#include "hh/game/GuestGoals.h"
#include "hh/game/GuestPsychology.h"
#include "hh/game/GuestPsychologyArchive.h"
#include "hh/game/GuestStay.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace hh::game {
namespace {
const ReservationView *findReservation(const SimulationView &view,
                                       EntityId guestId) noexcept {
  const auto found = std::find_if(
      view.reservations.begin(), view.reservations.end(),
      [&](const ReservationView &reservation) { return reservation.id == guestId; });
  return found == view.reservations.end() ? nullptr : &*found;
}

const PersonView *findActiveGuest(const SimulationView &view,
                                  EntityId guestId) noexcept {
  const auto found = std::find_if(
      view.people.begin(), view.people.end(), [&](const PersonView &person) {
        return person.kind == PersonKind::Guest && person.reservationId == guestId &&
               person.partyIndex == 0;
      });
  return found == view.people.end() ? nullptr : &*found;
}

void projectLegacySatisfaction(GuestPsychologySnapshot &snapshot,
                               const ReservationView &reservation,
                               const PersonView *person) noexcept {
  const int legacySatisfaction = static_cast<int>(std::clamp(
      std::lround(person ? person->satisfaction : reservation.satisfaction), 0L,
      100L));
  snapshot.satisfaction.room = legacySatisfaction;
  snapshot.satisfaction.service = legacySatisfaction;
  snapshot.satisfaction.cleanliness = legacySatisfaction;
  snapshot.satisfaction.food = legacySatisfaction;
  snapshot.satisfaction.amenities = legacySatisfaction;
  snapshot.satisfaction.convenience = legacySatisfaction;
  snapshot.satisfaction.value = legacySatisfaction;
  snapshot.satisfaction.arrivalDeparture = legacySatisfaction;
  snapshot.satisfaction.checkIn = legacySatisfaction;
  snapshot.satisfaction.noise = legacySatisfaction;
  snapshot.satisfaction.waits = legacySatisfaction;
  snapshot.satisfaction.expectationFit = legacySatisfaction;
  snapshot.satisfaction.overall = legacySatisfaction;
  snapshot.operational.serviceConfidence = legacySatisfaction;
  snapshot.operational.cleanlinessConfidence = legacySatisfaction;
  snapshot.operational.environmentComfort = legacySatisfaction;
  snapshot.operational.valuePerception = legacySatisfaction;
}

void projectLiveNeeds(GuestPsychologySnapshot &snapshot,
                      const PersonView *person) noexcept {
  if (!person)
    return;
  snapshot.needs.hunger =
      static_cast<int>(std::clamp(std::lround(person->hunger), 0L, 100L));
  snapshot.needs.energy =
      static_cast<int>(std::clamp(std::lround(person->rest), 0L, 100L));
}

} // namespace

GuestStayStage guestStayStage(const ReservationView &reservation,
                              const PersonView *leader) noexcept {
  if (reservation.walkedRelocated)
    return GuestStayStage::Relocated;
  if (reservation.completed)
    return leader && leader->state != PersonState::CheckedOut
               ? GuestStayStage::Leaving
               : GuestStayStage::Completed;
  if (!leader)
    return GuestStayStage::Booked;
  const bool walking = leader->state == PersonState::Traveling;
  if (reservation.checkoutStarted)
    return walking ? GuestStayStage::GoingToCheckOut
                   : GuestStayStage::WaitingToCheckOut;
  if (!reservation.checkedIn)
    return walking ? GuestStayStage::Arriving
                   : GuestStayStage::WaitingToCheckIn;
  if (walking)
    return GuestStayStage::GoingToRoom;
  return leader->state == PersonState::Sleeping ? GuestStayStage::Asleep
                                                : GuestStayStage::InRoom;
}

const char *guestStayStageName(GuestStayStage stage) noexcept {
  switch (stage) {
  case GuestStayStage::Booked: return "Booked";
  case GuestStayStage::Arriving: return "Arriving";
  case GuestStayStage::WaitingToCheckIn: return "Waiting to check in";
  case GuestStayStage::GoingToRoom: return "Going to room";
  case GuestStayStage::InRoom: return "In room";
  case GuestStayStage::Asleep: return "Asleep";
  case GuestStayStage::GoingToCheckOut: return "Going to check out";
  case GuestStayStage::WaitingToCheckOut: return "Waiting to check out";
  case GuestStayStage::Leaving: return "Leaving";
  case GuestStayStage::Completed: return "Stay complete";
  case GuestStayStage::Relocated: return "Left without checking in";
  }
  return "Unknown";
}

namespace detail {
int partySizeFor(GuestArchetype archetype, std::uint64_t randomValue,
                 int roomCapacity) noexcept {
  int size = 1;
  switch (archetype) {
  case GuestArchetype::CoupleLeisure:
    size = 2;
    break;
  case GuestArchetype::FamilyLeisure:
    size = 3 + static_cast<int>(randomValue % 2);
    break;
  case GuestArchetype::GroupTourTraveler:
  case GuestArchetype::SportsTeamTraveler:
    size = 2 + static_cast<int>(randomValue % 3);
    break;
  default:
    break;
  }
  return std::clamp(size, 1, std::clamp(roomCapacity, 1, 4));
}

bool remembers(const GuestPsychologySnapshot &psychology,
               ExperienceEventType type) noexcept {
  return std::any_of(
      psychology.memories.begin(), psychology.memories.end(),
      [&](const GuestMemory &memory) { return memory.type == type; });
}

GuestPsychologySnapshot
liveGuestPsychology(const ReservationView &source, const PersonView *person,
                    std::int64_t elapsedSeconds) {
  const auto *reservation = &source;
  const EntityId guestId = source.id;
  GuestPsychology service(0);
  const bool archived = !reservation->psychologyArchive.empty();
  if (archived) {
    auto restored =
        detail::deserializeGuestPsychology(reservation->psychologyArchive);
    if (restored.guestId != guestId || restored.profile != reservation->profile)
      throw std::invalid_argument("guest psychology archive identity mismatch");
    service.restoreGuest(restored);
  } else {
    service.initializeGuest(guestId, reservation->profile);
  }
  auto currentPsychology = *service.snapshot(guestId);
  const int waitSeconds = person ? person->queueWaitSeconds
                                 : reservation->checkInWaitSeconds;
  const int tolerance = person && person->queueToleranceSeconds > 0
                            ? person->queueToleranceSeconds
                            : detail::queueToleranceFor(reservation->profile);
  if (waitSeconds > tolerance + 10 * 60 &&
      !remembers(currentPsychology, ExperienceEventType::LongCheckInQueue)) {
    ExperienceEvent event;
    event.type = ExperienceEventType::LongCheckInQueue;
    event.timestampSeconds = elapsedSeconds;
    event.locationId = reservation->roomId;
    event.category = ExperienceCategory::ArrivalDeparture;
    event.observedValue = waitSeconds;
    event.expectedValue = tolerance;
    event.rawImpact = -50;
    event.memorySalience = 10000;
    event.memoryHalfLifeHours = 24;
    event.complaintEligible = true;
    service.recordExperience(guestId, event);
    currentPsychology = *service.snapshot(guestId);
  }

  if (!archived)
    projectLegacySatisfaction(currentPsychology, *reservation, person);
  projectLiveNeeds(currentPsychology, person);
  if (waitSeconds > tolerance + 10 * 60) {
    currentPsychology.satisfaction.checkIn =
        std::min(currentPsychology.satisfaction.checkIn, 20);
    currentPsychology.satisfaction.waits =
        std::min(currentPsychology.satisfaction.waits, 20);
    currentPsychology.satisfaction.arrivalDeparture =
        std::min(currentPsychology.satisfaction.arrivalDeparture, 20);
  }
  return currentPsychology;
}
} // namespace detail

GuestPsychologySnapshot Simulation::guestPsychology(EntityId guestId) const {
  const auto current = view();
  const auto *reservation = findReservation(current, guestId);
  if (!reservation)
    throw std::invalid_argument("guest psychology state not found");
  return detail::liveGuestPsychology(*reservation,
                                     findActiveGuest(current, guestId),
                                     current.elapsedSeconds);
}

GoalSelection
Simulation::chooseGuestGoal(EntityId guestId,
                            const GuestOpportunitySnapshot &opportunities) const {
  const auto current = view();
  const auto *reservation = findReservation(current, guestId);
  if (!reservation)
    return hh::game::chooseGuestGoal(guestId, opportunities);

  const auto psychology = guestPsychology(guestId);
  const auto personalized =
      applyGuestPreferences(psychology.preferences, opportunities);
  const auto scheduled = applyGuestArchetypeRoutine(
      reservation->profile, current.hour, personalized);
  if (reservation->guestGroupArchive.empty())
    return hh::game::chooseGuestGoal(guestId, scheduled);

  const auto group = detail::deserializeGuestGroup(reservation->guestGroupArchive);
  return chooseGuestGroupMemberGoal(guestId, group, scheduled);
}

SatisfactionBreakdown
Simulation::finalizeStaySatisfaction(EntityId guestId) const {
  return guestPsychology(guestId).satisfaction;
}

} // namespace hh::game
