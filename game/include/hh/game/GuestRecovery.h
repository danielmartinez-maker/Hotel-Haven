#pragma once

#include "hh/game/GuestPsychology.h"

#include <optional>
#include <string>

namespace hh::game {

// Ways a manager can make up for a complaint while the guest is still staying.
enum class GuestRecoveryOption {
  ApologyOnly,
  FreeDrink,
  PartialRoomRefund,
  FullNightRefund,
  RoomUpgrade
};

// What the hotel can offer right now. The simulation derives this from the
// actual staff, room and venue state; the domain model never guesses it.
struct GuestRecoveryContext {
  double staffHospitality{0.5};
  double guestForgiveness{0.8};
  double responseMinutes{};
  bool causeFixed{};
  bool barOpen{};
  bool upgradeAvailable{};
};

struct GuestRecoveryOutcome {
  // Points of the original incident that are made good, 0..magnitude.
  int reduction{};
  // Set when the option cannot be used; reduction is then zero.
  std::string unavailableReason;
  explicit operator bool() const noexcept { return unavailableReason.empty(); }
};

[[nodiscard]] double recoveryResponseFactor(double responseMinutes) noexcept;
[[nodiscard]] GuestRecoveryOutcome
calculateGuestRecovery(const Complaint &complaint, GuestRecoveryOption option,
                       const GuestRecoveryContext &context);

} // namespace hh::game
