#include "WorldView.h"
#include <string>

namespace hh::client {

WorldAssetSet resolveWorldAssets(const WorldAssetResolver &resolver) {
  WorldAssetSet assets;
  assets.straightStair = resolver("HH_A030");
  assets.guestBed = resolver("HH_A113");
  assets.nightstand = resolver("HH_A121");
  assets.guestDesk = resolver("HH_A126");
  assets.bathroomVanity = resolver("HH_A166");
  assets.bathroomToilet = resolver("HH_A169");
  assets.showerGlass = resolver("HH_A171");
  assets.receptionDesk = resolver("HH_A186");
  assets.pottedPlant = resolver("HH_A396");
  assets.treeSmall = resolver("HH_A444");
  assets.treeLarge = resolver("HH_A445");
  assets.hedge = resolver("HH_A442");
  assets.streetLamp = resolver("HH_A434");
  assets.singleBed = resolver("HH_A111");
  assets.chair = resolver("HH_A129");
  assets.bedsideLamp = resolver("HH_A125");
  assets.floorLamp = resolver("HH_A205");
  assets.bathtub = resolver("HH_A173");
  assets.wallSconce = resolver("HH_A177");
  assets.securityCamera = resolver("HH_A342");
  assets.passengerElevator = resolver("HH_A026");
  assets.serviceElevator = resolver("HH_A028");
  assets.generator = resolver("HH_A745");
  assets.waterTank = resolver("HH_A744");
  assets.linenShelf = resolver("HH_A304");
  assets.suitcase = resolver("HH_A777");
  const auto range = [&](std::vector<WorldAssetVisual> &out, int first,
                         int last) {
    for (int number = first; number <= last; ++number)
      out.push_back(resolver("HH_A" + std::to_string(number)));
  };
  assets.bedVariants = {resolver("HH_A112"), resolver("HH_A114")};
  range(assets.guests, 451, 480);
  range(assets.guests, 781, 790);
  range(assets.receptionists, 481, 482);
  range(assets.housekeepers, 487, 488);
  range(assets.maintenance, 495, 496);
  return assets;
}

} // namespace hh::client
