#pragma once

#include "hh/game/GuestPsychology.h"

#include <cstdint>

namespace hh::game {

// Where a booking is in its journey through the hotel. Derived from the
// reservation and its leading guest so it can never disagree with them.
enum class GuestStayStage {
  Booked,
  Arriving,
  WaitingToCheckIn,
  GoingToRoom,
  InRoom,
  Asleep,
  GoingToCheckOut,
  WaitingToCheckOut,
  Leaving,
  Completed,
  Relocated
};

[[nodiscard]] GuestStayStage
guestStayStage(const ReservationView &reservation,
               const PersonView *leader) noexcept;
[[nodiscard]] const char *guestStayStageName(GuestStayStage stage) noexcept;

namespace detail {
// Couples travel in twos, families in threes or fours, tours and teams in twos
// to fours; everyone else alone. Never more people than the room sleeps.
[[nodiscard]] int partySizeFor(GuestArchetype archetype,
                               std::uint64_t randomValue,
                               int roomCapacity) noexcept;

// Psychology of one booking as it stands now. Unlike Simulation::
// guestPsychology this needs no copy of the whole simulation view.
[[nodiscard]] GuestPsychologySnapshot
liveGuestPsychology(const ReservationView &reservation,
                    const PersonView *leader, std::int64_t elapsedSeconds);

[[nodiscard]] bool remembers(const GuestPsychologySnapshot &psychology,
                             ExperienceEventType type) noexcept;
} // namespace detail

} // namespace hh::game
