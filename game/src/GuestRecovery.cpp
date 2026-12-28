#include "hh/game/GuestRecovery.h"

#include <algorithm>
#include <cmath>

namespace hh::game {
namespace {
double baseReduction(GuestRecoveryOption option) noexcept {
  switch (option) {
  case GuestRecoveryOption::ApologyOnly:
    return 10.0;
  case GuestRecoveryOption::FreeDrink:
    return 15.0;
  case GuestRecoveryOption::PartialRoomRefund:
    return 25.0;
  case GuestRecoveryOption::RoomUpgrade:
    return 35.0;
  case GuestRecoveryOption::FullNightRefund:
    return 45.0;
  }
  return 0.0;
}
} // namespace

double recoveryResponseFactor(double responseMinutes) noexcept {
  if (responseMinutes <= 5.0)
    return 1.25;
  if (responseMinutes <= 15.0)
    return 1.0;
  if (responseMinutes <= 30.0)
    return 0.8;
  if (responseMinutes <= 60.0)
    return 0.6;
  return 0.4;
}

GuestRecoveryOutcome
calculateGuestRecovery(const Complaint &complaint, GuestRecoveryOption option,
                       const GuestRecoveryContext &context) {
  if (complaint.resolved)
    return {0, "This complaint is already resolved"};
  switch (option) {
  case GuestRecoveryOption::ApologyOnly:
    if (!context.causeFixed)
      return {0, "Fix the cause before apologizing"};
    break;
  case GuestRecoveryOption::FreeDrink:
    if (!context.barOpen)
      return {0, "The hotel has no open bar"};
    if (complaint.urgency != ComplaintUrgency::Low &&
        complaint.urgency != ComplaintUrgency::Medium)
      return {0, "This complaint is too serious for a free drink"};
    break;
  case GuestRecoveryOption::RoomUpgrade:
    if (!context.upgradeAvailable)
      return {0, "No better room is ready"};
    break;
  case GuestRecoveryOption::PartialRoomRefund:
  case GuestRecoveryOption::FullNightRefund:
    break;
  default:
    return {0, "Unknown recovery option"};
  }
  const double effect = baseReduction(option) *
                        std::clamp(context.staffHospitality, 0.0, 1.0) *
                        std::clamp(context.guestForgiveness, 0.0, 1.0) *
                        recoveryResponseFactor(context.responseMinutes);
  return {std::clamp(static_cast<int>(std::lround(effect)), 1,
                     std::max(1, complaint.magnitude)),
          {}};
}

} // namespace hh::game
