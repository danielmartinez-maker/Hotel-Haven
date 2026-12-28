#include "hh/game/BuildJobs.h"
#include "hh/game/Construction.h"
#include "hh/game/GuestRecovery.h"
#include "hh/game/GuestStay.h"
#include "hh/game/Simulation.h"
#include "hh/game/SimulationEconomyBridge.h"
#include <algorithm>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>

using namespace hh::game;

namespace {
void require(bool value, const std::string &message) {
  if (!value)
    throw std::runtime_error(message);
}

Simulation busyHotel(std::uint64_t seed) {
  auto sim = Simulation::tutorial(seed);
  require(sim.loadDefinitions(R"({"baseDemand":100})").ok, "definitions");
  return sim;
}

const ReservationView &booking(const SimulationView &view, EntityId id) {
  for (const auto &reservation : view.reservations)
    if (reservation.id == id)
      return reservation;
  throw std::runtime_error("booking not found");
}

const PersonView *leaderOf(const SimulationView &view, EntityId id) {
  for (const auto &person : view.people)
    if (person.kind == PersonKind::Guest && person.reservationId == id &&
        person.partyIndex == 0)
      return &person;
  return nullptr;
}

int count(const GuestPsychologySnapshot &guest, ExperienceEventType type) {
  return static_cast<int>(
      std::count_if(guest.memories.begin(), guest.memories.end(),
                    [&](const GuestMemory &memory) {
                      return memory.type == type;
                    }));
}

EntityId firstStaying(const SimulationView &view) {
  for (const auto &reservation : view.reservations)
    if (reservation.checkedIn && !reservation.checkoutStarted)
      return reservation.id;
  return 0;
}

// Adds a complaint the simulation did not cause itself, so tests control its
// type and urgency.
std::size_t complain(Simulation &sim, EntityId guest, ExperienceEventType type,
                     int impact) {
  ExperienceEvent event;
  event.type = type;
  event.category = ExperienceCategory::Service;
  event.timestampSeconds = sim.view().elapsedSeconds;
  event.rawImpact = impact;
  event.complaintEligible = true;
  require(sim.recordGuestExperience(guest, event).ok, "complaint fixture");
  const auto complaints = sim.guestPsychology(guest).complaints;
  require(!complaints.empty(), "no complaint was raised");
  return complaints.size() - 1;
}

void party_sizes_follow_archetype_and_beds() {
  using detail::partySizeFor;
  require(partySizeFor(GuestArchetype::CoupleLeisure, 5, 4) == 2, "couple");
  require(partySizeFor(GuestArchetype::FamilyLeisure, 0, 4) == 3 &&
              partySizeFor(GuestArchetype::FamilyLeisure, 1, 4) == 4,
          "family");
  require(partySizeFor(GuestArchetype::FamilyLeisure, 1, 2) == 2,
          "family did not fit the beds");
  require(partySizeFor(GuestArchetype::BusinessTraveler, 7, 4) == 1, "single");
  require(partySizeFor(GuestArchetype::CoupleLeisure, 0, 0) == 1, "no beds");
}

void parties_arrive_stay_and_leave_together() {
  auto sim = busyHotel(31);
  bool sawParty = false, sawPartyInRoom = false;
  std::set<EntityId> parties;
  for (int hour = 0; hour < 96; ++hour) {
    sim.step(3600);
    const auto view = sim.view();
    std::map<EntityId, int> present;
    for (const auto &person : view.people)
      if (person.kind == PersonKind::Guest &&
          person.state != PersonState::CheckedOut)
        ++present[person.reservationId];
    for (const auto &reservation : view.reservations) {
      const auto room =
          std::find_if(view.rooms.begin(), view.rooms.end(),
                       [&](const auto &r) { return r.id == reservation.roomId; });
      require(room != view.rooms.end() &&
                  reservation.partySize <= room->beds * 2,
              "a party outgrew its room");
      if (present.contains(reservation.id) && !reservation.completed)
        require(present[reservation.id] == reservation.partySize,
                "a party was split up");
      if (reservation.partySize > 1) {
        sawParty = true;
        if (reservation.checkedIn && !reservation.checkoutStarted)
          sawPartyInRoom = true;
        if (reservation.completed && !reservation.walkedRelocated)
          parties.insert(reservation.id);
      }
    }
  }
  require(sawParty && sawPartyInRoom, "no couple or family ever stayed");
  require(!parties.empty(), "no party finished a stay");
}

void good_arrivals_are_remembered() {
  auto sim = busyHotel(32);
  bool fast = false, clean = false;
  for (int hour = 0; hour < 30 && !(fast && clean); ++hour) {
    sim.step(3600);
    const auto view = sim.view();
    for (const auto &reservation : view.reservations)
      if (reservation.checkedIn) {
        const auto guest = sim.guestPsychology(reservation.id);
        const auto quick = count(guest, ExperienceEventType::FastCheckIn);
        const auto tidy =
            count(guest, ExperienceEventType::ExcellentRoomCleanliness);
        require(quick <= 1 && tidy <= 1, "an arrival was remembered twice");
        if (reservation.checkInWaitSeconds <= 300)
          require(quick == 1, "a fast check-in was not remembered");
        else
          require(quick == 0, "a slow check-in was remembered as fast");
        fast |= quick == 1;
        clean |= tidy == 1;
      }
  }
  require(fast, "no fast check-in was remembered");
  require(clean, "no clean room was remembered");
}

void unstaffed_desk_costs_one_queue_memory() {
  auto sim = busyHotel(33);
  EntityId receptionist = 0;
  for (const auto &person : sim.view().people)
    if (person.kind == PersonKind::Receptionist)
      receptionist = person.id;
  require(sim.fireStaff(receptionist).ok, "fixture");
  sim.step(12 * 3600);
  int walked = 0;
  for (const auto &reservation : sim.view().reservations)
    if (reservation.walkedRelocated) {
      ++walked;
      require(count(sim.guestPsychology(reservation.id),
                    ExperienceEventType::LongCheckInQueue) == 1,
              "abandoning a queue was not remembered exactly once");
    }
  require(walked > 0, "nobody gave up waiting");
}

void night_work_disturbs_sleepers_once_a_night() {
  auto sim = busyHotel(34);
  sim.step(12 * 3600); // 02:00 on the first night
  // Keep maintenance working all night beside the ground-floor rooms.
  require(sim.hireStaff({"Night", PersonKind::Maintenance, 20, 12, 40}).ok &&
              sim.hireStaff({"Dawn", PersonKind::Maintenance, 20, 12, 40}).ok,
          "night crew");
  sim.addConstructionMaterials({200, 200, 200, 200, 200});
  for (int x = 14; x < 26; x += 2) {
    require(sim.buildTile({0, x, 7}, TileKind::Floor).ok, "alcove");
    BuildPlan plan;
    plan.construction.placements.push_back({"chair", {0, x, 7}, 0});
    plan.workSeconds = 3 * 3600;
    require(sim.queueBuild(plan).ok, "night build");
  }
  sim.step(4 * 3600); // 06:00
  int disturbed = 0;
  for (const auto &reservation : sim.view().reservations)
    if (reservation.checkedIn) {
      const int noise = count(sim.guestPsychology(reservation.id),
                              ExperienceEventType::NoiseDisturbance);
      require(noise <= 1, "one night was held against the hotel twice");
      disturbed += noise;
    }
  require(disturbed > 0, "building beside sleeping guests woke nobody");
}

void refunds_cost_money_and_restore_satisfaction() {
  SimulationEconomyBridge bridge = SimulationEconomyBridge::tutorial(35);
  require(bridge.loadDefinitions(R"({"baseDemand":100})").ok, "definitions");
  bridge.step(6 * 3600);
  const auto guest = firstStaying(bridge.view());
  require(guest != 0, "nobody checked in");
  // The bridge owns its simulation, so work through a save to add a complaint.
  auto sim = Simulation::load(bridge.physicalSimulation().save());
  const auto index = complain(sim, guest, ExperienceEventType::StaffRudeness, -60);
  const auto before = sim.view();
  const auto stay = booking(before, guest);
  const auto mood = sim.guestPsychology(guest).satisfaction.overall;

  require(sim.resolveGuestComplaint(guest, index,
                                    GuestRecoveryOption::PartialRoomRefund)
              .ok,
          "refund rejected");
  const auto after = sim.view();
  const auto cost = stay.nightlyRateCents / 2;
  require(after.economy.cashCents == before.economy.cashCents - cost &&
              after.economy.guestCompensationCents == cost &&
              after.economy.revenueCents == before.economy.revenueCents &&
              booking(after, guest).compensationCents == cost,
          "half-night refund was not half a night");
  require(sim.guestPsychology(guest).complaints[index].resolved &&
              sim.guestPsychology(guest).satisfaction.overall > mood &&
              booking(after, guest).satisfaction > stay.satisfaction,
          "the refund did not cheer the guest up");

  const auto saved = sim.save();
  require(!sim.resolveGuestComplaint(guest, index,
                                     GuestRecoveryOption::FullNightRefund) &&
              !sim.resolveGuestComplaint(guest, 999,
                                         GuestRecoveryOption::FullNightRefund) &&
              !sim.resolveGuestComplaint(999999, 0,
                                         GuestRecoveryOption::FullNightRefund) &&
              sim.save() == saved,
          "a refused recovery changed the hotel");
  require(Simulation::load(saved).save() == saved, "refund did not save");
}

void bridge_ledger_accepts_compensation() {
  auto bridge = SimulationEconomyBridge::tutorial(36);
  require(bridge.loadDefinitions(R"({"baseDemand":100})").ok, "definitions");
  EntityId receptionist = 0;
  for (const auto &person : bridge.view().people)
    if (person.kind == PersonKind::Receptionist)
      receptionist = person.id;
  // A desk that opens late leaves a queue long enough to complain about.
  require(bridge.setStaffShift(receptionist, 8, 22).ok, "shift");
  bool refunded = false;
  for (int step = 0; step < 24 * 40 && !refunded; ++step) {
    bridge.step(900);
    const auto view = bridge.view();
    for (const auto &reservation : view.reservations) {
      if (!leaderOf(view, reservation.id) || reservation.completed)
        continue;
      const auto guest =
          bridge.physicalSimulation().guestPsychology(reservation.id);
      for (std::size_t i = 0; i < guest.complaints.size() && !refunded; ++i)
        if (!guest.complaints[i].resolved) {
          require(bridge
                      .resolveGuestComplaint(
                          reservation.id, i,
                          GuestRecoveryOption::FullNightRefund)
                      .ok,
                  "bridge refused a refund");
          require(bridge.view().economy.guestCompensationCents ==
                      reservation.nightlyRateCents,
                  "full-night refund was not a full night");
          refunded = true;
        }
      if (refunded)
        break;
    }
  }
  require(refunded, "the hotel never disappointed anyone in ten days");
  require(bridge.financialSnapshot().economics.reconciled, "ledger diverged");
  const auto saved = bridge.save();
  require(SimulationEconomyBridge::load(saved).save() == saved,
          "bridge did not save after a refund");
}

void apology_waits_for_the_fix_and_drinks_need_a_bar() {
  auto sim = busyHotel(37);
  sim.step(6 * 3600); // 20:00
  const auto guest = firstStaying(sim.view());
  require(guest != 0, "nobody checked in");
  const auto fixed = complain(sim, guest, ExperienceEventType::StaffRudeness, -30);
  require(sim.resolveGuestComplaint(guest, fixed,
                                    GuestRecoveryOption::ApologyOnly)
              .ok,
          "an apology for a finished incident was refused");
  require(sim.view().economy.guestCompensationCents == 0, "apology cost money");

  const auto drink = complain(sim, guest, ExperienceEventType::StaffRudeness, -31);
  bool openBar = false;
  for (const auto &venue : sim.foodServiceSnapshot().venues)
    openBar |= venue.channel == FoodOrderChannel::Bar && venue.enabled;
  const auto result =
      sim.resolveGuestComplaint(guest, drink, GuestRecoveryOption::FreeDrink);
  require(result.ok == openBar, "bar state was ignored: " + result.message);
  if (openBar)
    require(sim.view().economy.guestCompensationCents == 500, "drink price");

  // An empty hotel has no bar at all.
  Simulation bare(1, 12, 12, 1);
  require(!bare.guestRecoveryUnavailableReason(1, 0,
                                               GuestRecoveryOption::FreeDrink)
               .empty(),
          "recovery offered without a guest");
}

void upgrade_moves_the_whole_party() {
  for (std::uint64_t seed = 38; seed < 60; ++seed) {
    auto sim = Simulation::tutorial(seed); // normal demand leaves rooms free
    sim.step(5 * 3600);
    const auto view = sim.view();
    // Free the dearest room for the upgrade.
    const RoomView *vacant = nullptr;
    for (const auto &room : view.rooms)
      if (room.status == RoomStatus::VacantReady)
        vacant = &room;
    EntityId guest = 0;
    for (const auto &reservation : view.reservations)
      if (vacant && reservation.checkedIn && !reservation.checkoutStarted &&
          (!guest || reservation.partySize > 1))
        guest = reservation.id;
    if (!guest)
      continue;
    const auto before = booking(view, guest);
    const auto index =
        complain(sim, guest, ExperienceEventType::StaffRudeness, -60);
    for (const auto &room : view.rooms)
      require(sim.setRoomRate(room.id, room.id == vacant->id ? 400 : 100).ok,
              "rates");
    const auto result = sim.resolveGuestComplaint(
        guest, index, GuestRecoveryOption::RoomUpgrade);
    require(result.ok, "upgrade refused: " + result.message);
    const auto after = sim.view();
    require(booking(after, guest).roomId == vacant->id, "guest kept old room");
    for (const auto &room : after.rooms) {
      if (room.id == vacant->id)
        require(room.status == RoomStatus::Occupied, "new room not occupied");
      if (room.id == before.roomId)
        require(room.status == RoomStatus::VacantDirty,
                "old room did not go to housekeeping");
    }
    for (const auto &person : after.people)
      if (person.reservationId == guest)
        require(person.destination.x == vacant->door.x &&
                    person.destination.floor == vacant->door.floor,
                "part of the party stayed behind");
    const auto saved = sim.save();
    auto resumed = Simulation::load(saved);
    const double rest = (before.departureDay - view.day + 1) * 86400.0;
    sim.step(rest);
    resumed.step(rest);
    require(sim.save() == resumed.save(), "upgrade broke save and continue");
    require(booking(sim.view(), guest).completed, "upgraded guest never left");
    return;
  }
  throw std::runtime_error("no hotel had a room free for an upgrade");
}

void stay_stage_tells_the_journey() {
  ReservationView stay;
  PersonView guest;
  const auto is = [&](GuestStayStage expected, const PersonView *leader) {
    const auto actual = guestStayStage(stay, leader);
    require(actual == expected, std::string("expected ") +
                                    guestStayStageName(expected) + ", got " +
                                    guestStayStageName(actual));
  };
  is(GuestStayStage::Booked, nullptr);
  guest.state = PersonState::Traveling;
  is(GuestStayStage::Arriving, &guest);
  guest.state = PersonState::Waiting;
  is(GuestStayStage::WaitingToCheckIn, &guest);
  stay.checkedIn = true;
  guest.state = PersonState::Traveling;
  is(GuestStayStage::GoingToRoom, &guest);
  guest.state = PersonState::Idle;
  is(GuestStayStage::InRoom, &guest);
  guest.state = PersonState::Sleeping;
  is(GuestStayStage::Asleep, &guest);
  stay.checkoutStarted = true;
  guest.state = PersonState::Traveling;
  is(GuestStayStage::GoingToCheckOut, &guest);
  guest.state = PersonState::Waiting;
  is(GuestStayStage::WaitingToCheckOut, &guest);
  stay.completed = true;
  guest.state = PersonState::Traveling;
  is(GuestStayStage::Leaving, &guest);
  is(GuestStayStage::Completed, nullptr);
  stay.walkedRelocated = true;
  is(GuestStayStage::Relocated, nullptr);

  // The same stages show up while a real hotel runs.
  auto sim = Simulation::tutorial(39);
  std::set<GuestStayStage> seen;
  for (int sample = 0; sample < 3 * 1440; ++sample) {
    sim.step(60);
    const auto view = sim.view(false);
    for (const auto &reservation : view.reservations)
      seen.insert(
          guestStayStage(reservation, leaderOf(view, reservation.id)));
  }
  for (const auto stage :
       {GuestStayStage::Booked, GuestStayStage::WaitingToCheckIn,
        GuestStayStage::InRoom, GuestStayStage::Asleep})
    require(seen.contains(stage),
            std::string("never saw: ") + guestStayStageName(stage));
}

void step_size_and_saving_do_not_change_the_story() {
  auto whole = busyHotel(40);
  auto pieces = busyHotel(40);
  whole.step(5 * 86400);
  for (int hour = 0; hour < 5 * 24; ++hour) {
    pieces.step(3600);
    if (hour % 29 == 0)
      pieces = Simulation::load(pieces.save());
  }
  require(whole.save() == pieces.save(), "the same hotel told two stories");
}

void damaged_party_data_is_refused() {
  auto sim = busyHotel(41);
  sim.step(4 * 3600);
  const auto saved = sim.save();
  const auto refuse = [&](const std::string &name, std::size_t lineOffset,
                          const std::string &replacement) {
    auto broken = saved;
    auto at = broken.find("GUEST_STAYS ");
    const auto sizeEnd = broken.find('\n', at);
    const auto oldSize =
        std::stoul(broken.substr(at + 12, sizeEnd - at - 12));
    auto line = sizeEnd + 1;
    for (std::size_t i = 0; i < lineOffset; ++i)
      line = broken.find('\n', line) + 1;
    const auto end = broken.find('\n', line);
    const auto delta = static_cast<long>(replacement.size()) -
                       static_cast<long>(end - line);
    broken.replace(line, end - line, replacement);
    broken.replace(at + 12, sizeEnd - at - 12,
                   std::to_string(static_cast<long>(oldSize) + delta));
    try {
      (void)Simulation::load(broken);
    } catch (const std::invalid_argument &) {
      return;
    }
    throw std::runtime_error("accepted " + name);
  };
  const auto first = std::to_string(sim.view().reservations.front().id);
  refuse("a party of nine", 1, first + " 9 0 -1");
  refuse("negative compensation", 1, first + " 1 -5 -1");
  refuse("unexplained compensation", 1, first + " 1 5 -1");
  refuse("the wrong booking", 1, "1 1 0 -1");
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
  RUN(party_sizes_follow_archetype_and_beds);
  RUN(parties_arrive_stay_and_leave_together);
  RUN(good_arrivals_are_remembered);
  RUN(unstaffed_desk_costs_one_queue_memory);
  RUN(night_work_disturbs_sleepers_once_a_night);
  RUN(refunds_cost_money_and_restore_satisfaction);
  RUN(bridge_ledger_accepts_compensation);
  RUN(apology_waits_for_the_fix_and_drinks_need_a_bar);
  RUN(upgrade_moves_the_whole_party);
  RUN(stay_stage_tells_the_journey);
  RUN(step_size_and_saving_do_not_change_the_story);
  RUN(damaged_party_data_is_refused);
  return failures ? 1 : 0;
}
