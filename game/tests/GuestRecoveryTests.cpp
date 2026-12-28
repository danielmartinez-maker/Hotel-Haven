#include "hh/game/GuestPsychologyArchive.h"
#include "hh/game/GuestRecovery.h"
#include <iostream>
#include <stdexcept>
#include <string>

using namespace hh::game;

namespace {
void require(bool value, const std::string &message) {
  if (!value)
    throw std::runtime_error(message);
}

Complaint complaint(int magnitude, ComplaintUrgency urgency) {
  Complaint result;
  result.magnitude = magnitude;
  result.urgency = urgency;
  return result;
}

GuestRecoveryContext perfect(double minutes) {
  GuestRecoveryContext context;
  context.staffHospitality = 1.0;
  context.guestForgiveness = 1.0;
  context.responseMinutes = minutes;
  context.causeFixed = context.barOpen = context.upgradeAvailable = true;
  return context;
}

void base_effects_and_response_bands_match_the_design() {
  const auto serious = complaint(90, ComplaintUrgency::Medium);
  const auto at = [&](GuestRecoveryOption option, double minutes) {
    return calculateGuestRecovery(serious, option, perfect(minutes)).reduction;
  };
  require(at(GuestRecoveryOption::ApologyOnly, 10) == 10, "apology base");
  require(at(GuestRecoveryOption::FreeDrink, 10) == 15, "drink base");
  require(at(GuestRecoveryOption::PartialRoomRefund, 10) == 25, "half refund");
  require(at(GuestRecoveryOption::RoomUpgrade, 10) == 35, "upgrade base");
  require(at(GuestRecoveryOption::FullNightRefund, 10) == 45, "full refund");
  require(recoveryResponseFactor(5) == 1.25 && recoveryResponseFactor(15) == 1 &&
              recoveryResponseFactor(30) == 0.8 &&
              recoveryResponseFactor(60) == 0.6 &&
              recoveryResponseFactor(61) == 0.4,
          "response bands");
}

void unavailable_options_say_why() {
  auto context = perfect(1);
  const auto medium = complaint(40, ComplaintUrgency::Medium);
  context.causeFixed = false;
  require(calculateGuestRecovery(medium, GuestRecoveryOption::ApologyOnly,
                                 context)
                  .unavailableReason == "Fix the cause before apologizing",
          "apology without a fix was accepted");
  require(!calculateGuestRecovery(complaint(70, ComplaintUrgency::High),
                                  GuestRecoveryOption::FreeDrink, context),
          "a free drink settled a serious complaint");
  context.barOpen = false;
  require(!calculateGuestRecovery(medium, GuestRecoveryOption::FreeDrink,
                                  context),
          "a free drink was served without a bar");
  context.upgradeAvailable = false;
  require(!calculateGuestRecovery(medium, GuestRecoveryOption::RoomUpgrade,
                                  context),
          "an upgrade was given without a room");
  auto resolved = medium;
  resolved.resolved = true;
  require(!calculateGuestRecovery(resolved, GuestRecoveryOption::FullNightRefund,
                                  context),
          "a resolved complaint was compensated again");
}

void reduction_never_exceeds_the_incident() {
  const auto outcome =
      calculateGuestRecovery(complaint(26, ComplaintUrgency::Low),
                             GuestRecoveryOption::FullNightRefund, perfect(1));
  require(outcome && outcome.reduction == 26, "recovery overshot the incident");
}

void resolving_restores_satisfaction_exactly_once() {
  GuestPsychology service(9);
  GuestProfileView profile;
  service.initializeGuest(5, profile);
  ExperienceEvent event;
  event.type = ExperienceEventType::DirtyBathroom;
  event.category = ExperienceCategory::Cleanliness;
  event.timestampSeconds = 100;
  event.rawImpact = -50;
  event.complaintEligible = true;
  service.recordExperience(5, event);
  const auto before = *service.snapshot(5);
  require(before.complaints.size() == 1 && before.satisfaction.cleanliness == 20,
          "complaint fixture");

  require(!service.resolveComplaint(5, 1, 25), "missing complaint resolved");
  require(service.resolveComplaint(5, 0, 25), "complaint did not resolve");
  const auto after = *service.snapshot(5);
  require(after.complaints[0].resolved && after.memories[0].resolved &&
              after.memories[0].magnitude == 25 &&
              after.satisfaction.cleanliness == 45 &&
              after.satisfaction.overall > before.satisfaction.overall,
          "resolution did not restore the affected category");
  require(!service.resolveComplaint(5, 0, 25) && *service.snapshot(5) == after,
          "one complaint was resolved twice");
  require(detail::deserializeGuestPsychology(
              detail::serializeGuestPsychology(after)) == after,
          "resolved state did not survive its archive");
}
} // namespace

int main() {
  try {
    base_effects_and_response_bands_match_the_design();
    unavailable_options_say_why();
    reduction_never_exceeds_the_incident();
    resolving_restores_satisfaction_exactly_once();
  } catch (const std::exception &error) {
    std::cerr << "FAIL: " << error.what() << '\n';
    return 1;
  }
  std::cout << "All guest recovery tests passed\n";
  return 0;
}
