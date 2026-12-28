#include "Client.h"
#include "Final06UiCommandAdapter.h"
#include "LiveBuildCatalog.h"

#include <algorithm>

namespace hh::client {

void Client::previewBuildAt(hh::game::Position position) {
  const BuildTarget target{tool, position, buildTurns, snapshot.rooms.size()};
  const auto check = previewBuildTool(simulation, target, construction);
  ghost = constructionFor(target, construction);
  previewValid = check.ok;
  buildPreview = {};
  buildPreview.requestId = ++previewRequestSerial;
  buildPreview.itemId = toolName(tool);
  buildPreview.valid = check.ok;
  buildPreview.reasonCode = check.ok ? std::string{} : "BUILD_REJECTED";
  buildPreview.reasonText = check.message;
  buildPreview.costCents = check.costCents;
  buildPreview.floor = position.floor;
  buildPreview.x = position.x;
  buildPreview.y = position.y;
  buildPreview.rotationQuarterTurns = buildTurns;
  notice = !check.ok ? wide(check.message)
           : toolRotates(tool)
               ? wide(rotationText(tool, buildTurns)) +
                     L" · click to build · R turns it"
               : L"Placement preview · click to build";
  refreshUi();
}

void Client::rotateBuild() {
  buildTurns = (buildTurns + 1) % 4;
  if (hoverX >= 0 && hoverY >= 0)
    previewBuildAt({floor, hoverX, hoverY});
  else
    notice = wide(rotationText(tool, buildTurns));
}

void Client::refreshUi() {
  if (!uiConfigured) {
    ui = hh::frontend::GameUiRuntime(
        [this](const hh::frontend::UiCommand &command) {
          return dispatchUiCommand(command);
        });
    uiConfigured = true;
  }
  GameUiBridgeContext contextView;
  contextView.simulationSpeed = speed;
  contextView.activeFloor = floor;
  contextView.cutaway = wallMode == hh::renderer::WallRenderMode::Cutaway;
  contextView.currentTool = toolName(tool);
  contextView.buildPreview = buildPreview;
  auto source =
      makeGameUiSnapshotSource(simulation, snapshot, contextView);
  attachLiveBuildCatalog(source);
  ui.update(source);
  hudModel.update(ui.snapshot().hud);
  alertCenter.ingest(ui.snapshot().alerts);
  objectiveUi.update(ui.snapshot().objectives);
  operationsDashboard.update(ui.snapshot().operations);
  economyDashboard.update(ui.snapshot().economy);
}

hh::frontend::UiCommandResult
Client::dispatchUiCommand(const hh::frontend::UiCommand &command) {
  using namespace hh::frontend;

  GameUiCommandHooks hooks;
  hooks.setSimulationSpeed = [this](SimulationSpeed requested) {
    const int value = static_cast<int>(requested);
    if (value > 0)
      priorSpeed = value;
    speed = value;
    return UiCommandResult{true, {}, value == 0 ? "Simulation paused"
                                                : "Simulation speed changed"};
  };
  hooks.saveGame = [this] {
    const bool ok = save();
    return UiCommandResult{ok, ok ? std::string{} : "SAVE_FAILED",
                           ok ? "Campaign saved" : "Campaign save failed"};
  };
  hooks.loadGame = [this] {
    const bool ok = load();
    return UiCommandResult{ok, ok ? std::string{} : "LOAD_FAILED",
                           ok ? "Campaign loaded" : "Campaign load failed"};
  };
  hooks.openSettings = [this] {
    page = Page::Settings;
    tabScroll = 0;
    return UiCommandResult{true, {}, {}};
  };
  hooks.openInspector = [this](EntityId id) {
    selected = id;
    ui.openInspector(id);
    const auto found = std::find_if(
        ui.snapshot().entities.begin(), ui.snapshot().entities.end(),
        [id](const UiEntitySnapshot &entity) { return entity.id == id; });
    if (found == ui.snapshot().entities.end())
      return;
    switch (found->kind) {
    case InspectorKind::Room: page = Page::Rooms; break;
    case InspectorKind::Guest: page = Page::Guests; break;
    case InspectorKind::Employee:
    case InspectorKind::Department: page = Page::Staff; break;
    case InspectorKind::Inventory: page = Page::Supplies; break;
    case InspectorKind::Task:
    case InspectorKind::ServiceVenue:
    case InspectorKind::BuildJob:
    case InspectorKind::Elevator:
    case InspectorKind::BuildingSystem: page = Page::Operations; break;
    }
    tabScroll = 0;
  };
  hooks.openManagementPanel = [this](ManagementPanelId panel) {
    ui.openManagementPanel(panel);
    switch (panel) {
    case ManagementPanelId::None: break;
    case ManagementPanelId::Operations: page = Page::Operations; break;
    case ManagementPanelId::Finance: page = Page::Finance; break;
    case ManagementPanelId::Alerts: page = Page::Alerts; break;
    case ManagementPanelId::Objectives: page = Page::Objectives; break;
    case ManagementPanelId::Build: page = Page::Build; break;
    case ManagementPanelId::Rooms: page = Page::Rooms; break;
    case ManagementPanelId::Guests: page = Page::Guests; break;
    case ManagementPanelId::Staff: page = Page::Staff; break;
    case ManagementPanelId::Supplies: page = Page::Supplies; break;
    }
    tabScroll = 0;
  };
  hooks.setOverlay = [this](OverlayId requested) {
    if (requested != OverlayId::None) {
      const auto available = std::find_if(
          ui.snapshot().overlays.begin(), ui.snapshot().overlays.end(),
          [requested](const OverlaySnapshot &snapshotView) {
            return snapshotView.id == requested;
          });
      if (available == ui.snapshot().overlays.end()) {
        return UiCommandResult{false, "OVERLAY_DATA_UNAVAILABLE",
                               "This overlay is waiting for an authoritative simulation snapshot"};
      }
    }

    Overlay rendererOverlay = Overlay::Natural;
    switch (requested) {
    case OverlayId::None:
      rendererOverlay = Overlay::Natural;
      break;
    case OverlayId::Cleanliness:
      rendererOverlay = Overlay::Cleanliness;
      break;
    case OverlayId::RoomStatus:
      rendererOverlay = Overlay::Status;
      break;
    case OverlayId::RoomQuality:
    case OverlayId::MaintenanceCondition:
      rendererOverlay = Overlay::Condition;
      break;
    case OverlayId::GuestSatisfaction:
      rendererOverlay = Overlay::GuestSatisfaction;
      break;
    case OverlayId::OpenTaskDensity:
      rendererOverlay = Overlay::OpenTaskDensity;
      break;
    case OverlayId::StaffUtilization:
      rendererOverlay = Overlay::StaffUtilization;
      break;
    case OverlayId::QueueWait:
      rendererOverlay = Overlay::QueueWait;
      break;
    case OverlayId::GuestTraffic:
    case OverlayId::StaffTraffic:
    case OverlayId::Noise:
    case OverlayId::Temperature:
    case OverlayId::ElectricalLoad:
    case OverlayId::WaterDemand:
    case OverlayId::ElevatorCongestion:
    case OverlayId::FireSafety:
    case OverlayId::SecurityCoverage:
    case OverlayId::Revenue:
      return UiCommandResult{false, "OVERLAY_RENDERER_UNAVAILABLE",
                             "Authoritative values exist only where exposed; this world renderer has no binding for the selected overlay yet"};
    }

    managementOverlay = requested;
    ui.setOverlay(requested);
    overlay = rendererOverlay;
    return UiCommandResult{true, {},
                           requested == OverlayId::None ? "Natural view"
                                                        : "Overlay selected"};
  };
  hooks.authorityCommand = [this](const UiCommand &authority) {
    if (authority.type == UiCommandType::BuildCancel) {
      buildPreview = {};
      previewValid = false;
      ghost.reset();
      tool = Tool::Inspect;
      return UiCommandResult{true, {}, "Build cancelled"};
    }
    if (authority.type == UiCommandType::BuildRotate) {
      if (!toolRotates(tool))
        return UiCommandResult{false, "BUILD_ROTATION_UNAVAILABLE",
                               "This item cannot be turned"};
      rotateBuild();
      return UiCommandResult{true, {}, rotationText(tool, buildTurns)};
    }
    if (authority.type == UiCommandType::BuildConfirm) {
      if (!buildPreview.valid || authority.integerValue !=
                                     static_cast<std::int64_t>(buildPreview.requestId)) {
        return UiCommandResult{false, "BUILD_PREVIEW_STALE",
                               "Placement must be revalidated before construction"};
      }
      const hh::game::Position position{buildPreview.floor, buildPreview.x,
                                        buildPreview.y};
      const auto out = applyBuildTool(
          simulation,
          {tool, position, buildPreview.rotationQuarterTurns,
           snapshot.rooms.size()},
          construction);
      if (out.ok && tool == Tool::Bedroom)
        selected = out.id;
      return UiCommandResult{out.ok, out.ok ? std::string{} : "BUILD_REJECTED",
                             out.message};
    }
    return dispatchFinal06UiCommand(simulation, authority);
  };

  return routeGameUiCommand(command, hooks);
}

} // namespace hh::client
