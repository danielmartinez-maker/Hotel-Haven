#include "Client.h"
#include "LiveBuildCatalog.h"
#include "UiDraw.h"
#include "hh/frontend/EconomyDashboard.h"
#include "hh/frontend/OverlayModel.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <iomanip>
#include <iterator>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace hh::client {
namespace {
using draw::Icon;
using hh::frontend::AlertSeverity;
using hh::frontend::InspectorKind;
using hh::frontend::OperationArea;
using hh::frontend::OverlayId;
using hh::frontend::UiCommand;
using hh::frontend::UiCommandType;
using hh::frontend::UiEntitySnapshot;

constexpr COLORREF Bg = RGB(236, 231, 218);
constexpr COLORREF Panel = RGB(251, 247, 238);
constexpr COLORREF Card = RGB(255, 255, 255);
constexpr COLORREF Ink = RGB(30, 47, 60);
constexpr COLORREF Muted = RGB(91, 103, 112);
constexpr COLORREF Accent = RGB(13, 122, 112);
constexpr COLORREF AccentSoft = RGB(219, 240, 235);
constexpr COLORREF Warning = RGB(158, 92, 8);
constexpr COLORREF WarningSoft = RGB(255, 238, 206);
constexpr COLORREF Critical = RGB(186, 52, 42);
constexpr COLORREF CriticalSoft = RGB(255, 225, 220);
constexpr COLORREF Line = RGB(226, 218, 202);
constexpr COLORREF Track = RGB(231, 226, 214);
// Bright fills for icons and meters; never used for small text.
constexpr COLORREF Gold = RGB(245, 180, 60);
constexpr COLORREF Good = RGB(64, 176, 118);
constexpr COLORREF Sky = RGB(70, 145, 214);
constexpr COLORREF Coral = RGB(236, 104, 80);
constexpr COLORREF Violet = RGB(142, 112, 200);

enum class ButtonTone {
  Normal,
  Warning,
  Critical,
};
constexpr COLORREF Chrome = RGB(22, 56, 72);
constexpr COLORREF ChromeRaised = RGB(35, 75, 93);
constexpr COLORREF ChromeText = RGB(255, 251, 241);
constexpr COLORREF ChromeMuted = RGB(178, 206, 214);
constexpr COLORREF ChromeLine = RGB(58, 104, 124);
constexpr COLORREF ChromeTrack = RGB(18, 44, 57);

void fill(HDC dc, RECT rect, COLORREF color) {
  HBRUSH brush = CreateSolidBrush(color);
  FillRect(dc, &rect, brush);
  DeleteObject(brush);
}

void drawText(HDC dc, HFONT font, const std::wstring &value, int x, int y,
              int width, int height, COLORREF color = Ink,
              UINT format = DT_LEFT | DT_WORDBREAK) {
  SelectObject(dc, font);
  SetTextColor(dc, color);
  SetBkMode(dc, TRANSPARENT);
  RECT rect{x, y, x + width, y + height};
  DrawTextW(dc, value.c_str(), -1, &rect, format | DT_NOPREFIX);
}

std::wstring permille(int value) {
  std::wostringstream out;
  out << std::fixed << std::setprecision(1) << static_cast<double>(value) / 10.0
      << L"%";
  return out.str();
}

COLORREF alertColor(AlertSeverity severity) {
  switch (severity) {
  case AlertSeverity::Info: return Accent;
  case AlertSeverity::Warning: return Warning;
  case AlertSeverity::Critical: return Critical;
  }
  return Accent;
}

std::wstring pageLabel(Page page) {
  constexpr std::array<const wchar_t *, 12> labels{
      L"Build",      L"Rooms",      L"Staff",      L"Guests",
      L"Supplies",   L"Operations", L"Finance",    L"Alerts",
      L"Objectives", L"Overlays",   L"Settings",   L"Guide"};
  return labels[static_cast<std::size_t>(page)];
}

// Short enough to sit under an icon.
std::wstring navPageLabel(Page page) {
  constexpr std::array<const wchar_t *, 12> labels{
      L"Build", L"Rooms",  L"Staff", L"Guests", L"Stock", L"Tasks",
      L"Money", L"Alerts", L"Goals", L"Views",  L"Setup", L"Guide"};
  return labels[static_cast<std::size_t>(page)];
}

Icon pageIcon(Page page) {
  constexpr std::array<Icon, 12> icons{
      Icon::Build,   Icon::Room,   Icon::Staff, Icon::Guests,
      Icon::Supplies, Icon::Operations, Icon::Finance, Icon::Alerts,
      Icon::Goals,   Icon::Views,  Icon::Settings, Icon::Guide};
  return icons[static_cast<std::size_t>(page)];
}

Icon toolIcon(Tool tool) {
  switch (tool) {
  case Tool::Bedroom:
  case Tool::DoubleBed:
  case Tool::SingleBed: return Icon::Room;
  case Tool::Wall:
  case Tool::ThinWall: return Icon::Wall;
  case Tool::Door:
  case Tool::ThinDoor:
  case Tool::Entrance: return Icon::Door;
  case Tool::Erase:
  case Tool::RemoveThinWall:
  case Tool::RemoveFurniture: return Icon::Remove;
  case Tool::Stairs: return Icon::Stairs;
  case Tool::Bathroom:
  case Tool::Toilet:
  case Tool::Sink:
  case Tool::Shower:
  case Tool::Bath: return Icon::Bath;
  case Tool::Lamp: return Icon::Lamp;
  case Tool::Plant: return Icon::Plant;
  case Tool::Chair:
  case Tool::WritingDesk:
  case Tool::Lobby: return Icon::Chair;
  case Tool::Desk: return Icon::Alerts;
  case Tool::StaffRoom: return Icon::Staff;
  case Tool::Closet:
  case Tool::Nightstand: return Icon::Supplies;
  case Tool::Floor: return Icon::Views;
  default: return Icon::Build;
  }
}

COLORREF goodness(int permilleValue) {
  return permilleValue >= 700 ? Good : permilleValue >= 450 ? Gold : Coral;
}

// "SLOW_CHECK_IN" reads "Slow check in".
std::wstring plainCode(const std::string &code) {
  auto text = wide(code);
  for (std::size_t index = 0; index < text.size(); ++index) {
    if (text[index] == L'_')
      text[index] = L' ';
    else if (index > 0 && text[index] >= L'A' && text[index] <= L'Z')
      text[index] = static_cast<wchar_t>(text[index] - L'A' + L'a');
  }
  return text;
}

std::wstring explain(const std::string &code, const std::string &message) {
  return message.empty() ? plainCode(code) : wide(message);
}

// Reads "67.5%" as 675; anything else is not a meter.
std::optional<int> percentPermille(const std::wstring &value) {
  if (value.size() < 2 || value.back() != L'%' ||
      value.find_first_not_of(L"0123456789.%") != std::wstring::npos)
    return std::nullopt;
  return static_cast<int>(std::wcstod(value.c_str(), nullptr) * 10.0 + .5);
}

// Prices read better without ".00".
std::wstring price(std::int64_t cents) {
  auto text = money(cents);
  if (text.ends_with(L".00"))
    text.resize(text.size() - 3);
  return text;
}

struct CardLook {
  Icon icon{Icon::Operations};
  COLORREF color{Accent};
  std::wstring title;
  std::wstring detail;
  std::wstring status;
  std::optional<int> meter;
};

CardLook cardLook(const Client &client, const UiEntitySnapshot &entity) {
  using hh::game::PersonKind;
  using hh::game::PersonState;
  using hh::game::RoomStatus;
  CardLook look;
  look.title = wide(entity.title);
  if (entity.kind == InspectorKind::Room) {
    look.icon = Icon::Room;
    if (look.title.find_first_not_of(L"0123456789") == std::wstring::npos)
      look.title = L"Room " + look.title;
    for (const auto &room : client.snapshot.rooms) {
      if (room.id != entity.id)
        continue;
      look.status = roomStatus(room.status);
      look.detail = price(room.nightlyRateCents) + L" a night · sleeps " +
                    std::to_wstring(room.capacity);
      if (room.status == RoomStatus::Incomplete)
        look.detail = std::to_wstring(room.diagnostics.size()) +
                      (room.diagnostics.size() == 1 ? L" thing" : L" things") +
                      L" still needed";
      else
        look.meter = static_cast<int>(room.cleanliness * 10.0);
      switch (room.status) {
      case RoomStatus::VacantReady: look.color = Good; break;
      case RoomStatus::Occupied: look.color = Sky; break;
      case RoomStatus::Reserved: look.color = Violet; break;
      case RoomStatus::Cleaning:
      case RoomStatus::Incomplete: look.color = Gold; break;
      case RoomStatus::VacantDirty:
      case RoomStatus::OutOfOrder: look.color = Coral; break;
      }
    }
    return look;
  }
  if (entity.kind == InspectorKind::Guest ||
      entity.kind == InspectorKind::Employee) {
    look.icon = Icon::Staff;
    for (const auto &person : client.snapshot.people) {
      if (person.id != entity.id)
        continue;
      look.status = personState(person.state);
      look.detail = wide(person.goal);
      if (person.kind == PersonKind::Guest) {
        const int mood = static_cast<int>(person.satisfaction * 10.0);
        look.icon = mood >= 450 ? Icon::Smile : Icon::Frown;
        look.color = goodness(mood);
        look.meter = mood;
      } else {
        // Staff cards show energy left, so a full bar is always good.
        const int energy = 1000 - static_cast<int>(person.fatigue * 10.0);
        look.meter = energy;
        look.color = person.state == PersonState::OffDuty ? Muted
                     : person.kind == PersonKind::Housekeeper ? Violet
                     : person.kind == PersonKind::Maintenance ? Gold
                                                              : Accent;
        std::wstring role = L"Front desk";
        if (person.kind == PersonKind::Housekeeper) role = L"Housekeeping";
        if (person.kind == PersonKind::Maintenance) role = L"Maintenance";
        look.detail = role + (look.detail.empty() ? L"" : L" · " + look.detail);
      }
    }
    return look;
  }
  look.icon = entity.kind == InspectorKind::Department ? Icon::Guests
              : entity.kind == InspectorKind::Inventory ? Icon::Supplies
                                                        : Icon::Operations;
  if (entity.kind == InspectorKind::Inventory)
    look.color = Gold;
  for (const auto &field : entity.fields) {
    if (field.label == "Status")
      look.status = wide(field.value);
    else if (look.detail.empty() && field.label != "Target" &&
             field.label != "Employee")
      look.detail = wide(field.label) + L": " + wide(field.value);
  }
  if (!entity.diagnostics.empty()) {
    look.color = Coral;
    look.detail = explain(entity.diagnostics.front().code,
                          entity.diagnostics.front().message);
  }
  return look;
}

bool belongs(Page page, InspectorKind kind) {
  switch (page) {
  case Page::Rooms: return kind == InspectorKind::Room;
  case Page::Guests: return kind == InspectorKind::Guest;
  case Page::Staff:
    return kind == InspectorKind::Employee || kind == InspectorKind::Department;
  case Page::Supplies:
    return kind == InspectorKind::Inventory || kind == InspectorKind::Task;
  case Page::Operations:
    return kind == InspectorKind::Task || kind == InspectorKind::ServiceVenue ||
           kind == InspectorKind::BuildJob || kind == InspectorKind::Elevator ||
           kind == InspectorKind::BuildingSystem;
  case Page::Build:
  case Page::Finance:
  case Page::Alerts:
  case Page::Objectives:
  case Page::Overlays:
  case Page::Settings:
  case Page::Guide: return false;
  }
  return false;
}

std::vector<const UiEntitySnapshot *> pageEntities(const Client &client, Page page) {
  std::vector<const UiEntitySnapshot *> result;
  for (const auto &entity : client.ui.snapshot().entities)
    if (belongs(page, entity.kind))
      result.push_back(&entity);
  return result;
}

std::wstring overlayName(OverlayId id) {
  if (id == OverlayId::None)
    return L"Natural view";
  const auto descriptors = hh::frontend::OverlayModel::requiredDescriptors();
  const auto found = std::find_if(descriptors.begin(), descriptors.end(),
                                  [id](const auto &value) { return value.id == id; });
  return found == descriptors.end() ? L"Overlay" : wide(found->label);
}

std::wstring keyName(int keyCode) {
  if ((keyCode >= '0' && keyCode <= '9') ||
      (keyCode >= 'A' && keyCode <= 'Z'))
    return std::wstring(1, static_cast<wchar_t>(keyCode));
  if (keyCode >= VK_F1 && keyCode <= VK_F24)
    return L"F" + std::to_wstring(keyCode - VK_F1 + 1);
  switch (keyCode) {
  case VK_UP: return L"Up";
  case VK_DOWN: return L"Down";
  case VK_LEFT: return L"Left";
  case VK_RIGHT: return L"Right";
  case VK_RETURN: return L"Enter";
  case VK_ESCAPE: return L"Esc";
  case VK_SPACE: return L"Space";
  case VK_TAB: return L"Tab";
  case VK_BACK: return L"Backspace";
  case VK_DELETE: return L"Delete";
  case VK_HOME: return L"Home";
  case VK_END: return L"End";
  case VK_PRIOR: return L"Page Up";
  case VK_NEXT: return L"Page Down";
  case VK_OEM_MINUS: return L"-";
  case VK_OEM_PLUS: return L"+";
  default: return L"Key " + std::to_wstring(keyCode);
  }
}

hh::frontend::OperationsFilter operationFilter(int filterIndex) {
  hh::frontend::OperationsFilter filter;
  if (filterIndex > 0)
    filter.area = static_cast<OperationArea>(filterIndex - 1);
  return filter;
}

std::wstring operationSortLabel(hh::frontend::OperationSort sort) {
  using hh::frontend::OperationSort;
  switch (sort) {
  case OperationSort::SchedulerOrder: return L"Scheduler";
  case OperationSort::PriorityHighFirst: return L"Priority";
  case OperationSort::OldestFirst: return L"Oldest";
  }
  return L"Scheduler";
}

std::size_t fieldSectionRows(
    const std::vector<hh::frontend::FieldSnapshot> &values) {
  return values.empty() ? 0 : values.size() + 1;
}

std::size_t financePageRows(const Client &client) {
  const auto &economy = client.economyDashboard.snapshot();
  switch (client.financeView) {
  case FinanceView::Overview:
    return 10;
  case FinanceView::Revenue:
    return fieldSectionRows(economy.departmentContribution) +
           fieldSectionRows(economy.bookingPace) +
           fieldSectionRows(economy.cancellationAndNoShow) +
           fieldSectionRows(economy.channelMix) +
           fieldSectionRows(economy.futureRateCalendar);
  case FinanceView::Market:
    return fieldSectionRows(economy.competitors) +
           fieldSectionRows(economy.demandBySegment);
  case FinanceView::Controls:
    return 0;
  case FinanceView::Risk:
    return fieldSectionRows(economy.debtSchedule) +
           economy.financingDiagnostics.size() +
           fieldSectionRows(economy.campaigns) +
           fieldSectionRows(economy.contracts);
  }
  return 0;
}

int pageScrollStep(const Client &client) {
  if (client.page == Page::Build) {
    return computeFinal07PanelLayout(
               client.width, client.height, client.uiSettings.scalePercent())
        .buildColumns;
  }
  if (client.page == Page::Settings &&
      client.settingsView == SettingsView::Controls)
    return 2;
  return 1;
}

std::size_t pageRows(const Client &client) {
  switch (client.page) {
  case Page::Rooms:
  case Page::Guests:
  case Page::Staff:
  case Page::Supplies: return pageEntities(client, client.page).size();
  case Page::Operations:
    return client.operationsDashboard.filteredCount(
        operationFilter(client.operationsFilter));
  case Page::Alerts: return client.alertCenter.active().size();
  case Page::Objectives: return client.objectiveUi.items().size();
  case Page::Overlays:
    return hh::frontend::OverlayModel::requiredDescriptors().size();
  case Page::Build: {
    std::size_t count = 0;
    for (const auto &item : client.ui.snapshot().buildCatalog) {
      const bool categoryMatches =
          client.buildCategoryFilter.empty() ||
          item.category == client.buildCategoryFilter;
      count += liveBuildTool(item.id).has_value() && categoryMatches;
    }
    return count;
  }
  case Page::Finance: return financePageRows(client);
  case Page::Settings:
    return client.settingsView == SettingsView::Controls
               ? hh::frontend::EditableKeyBindings.size()
               : 0;
  case Page::Guide: return 0;
  }
  return 0;
}
} // namespace

std::wstring wide(const std::string &source) {
  if (source.empty())
    return {};
  const int size = MultiByteToWideChar(CP_UTF8, 0, source.data(),
                                       static_cast<int>(source.size()), nullptr, 0);
  std::wstring result(static_cast<std::size_t>(size), L' ');
  MultiByteToWideChar(CP_UTF8, 0, source.data(), static_cast<int>(source.size()),
                      result.data(), size);
  return result;
}

std::wstring money(std::int64_t cents) {
  return wide(hh::frontend::EconomyDashboard::formatMoney(cents));
}

std::wstring compactMoney(std::int64_t cents) {
  const bool negative = cents < 0;
  const std::uint64_t magnitude =
      negative ? static_cast<std::uint64_t>(-(cents + 1)) + 1
               : static_cast<std::uint64_t>(cents);
  const double dollars = static_cast<double>(magnitude) / 100.0;

  double value = dollars;
  const wchar_t *suffix = L"";
  if (magnitude >= 100000000ULL) {
    value = dollars / 1000000.0;
    suffix = L"M";
  } else if (magnitude >= 100000ULL) {
    value = dollars / 1000.0;
    suffix = L"K";
  } else {
    return money(cents);
  }

  std::wostringstream out;
  if (negative)
    out << L"-";
  out << L"$" << std::fixed << std::setprecision(value >= 100.0 ? 0 : 1)
      << value << suffix;
  return out.str();
}

std::wstring roomStatus(hh::game::RoomStatus status) {
  switch (status) {
  case hh::game::RoomStatus::VacantReady: return L"Ready to sell";
  case hh::game::RoomStatus::Reserved: return L"Reserved";
  case hh::game::RoomStatus::Occupied: return L"Occupied";
  case hh::game::RoomStatus::VacantDirty: return L"Needs cleaning";
  case hh::game::RoomStatus::Cleaning: return L"Cleaning";
  case hh::game::RoomStatus::OutOfOrder: return L"Out of service";
  case hh::game::RoomStatus::Incomplete: return L"Incomplete";
  }
  return L"Unknown";
}

std::wstring personState(hh::game::PersonState state) {
  switch (state) {
  case hh::game::PersonState::OffDuty: return L"Off duty";
  case hh::game::PersonState::Idle: return L"Idle";
  case hh::game::PersonState::Traveling: return L"Traveling";
  case hh::game::PersonState::Working: return L"Working";
  case hh::game::PersonState::Waiting: return L"Waiting";
  case hh::game::PersonState::Sleeping: return L"Sleeping";
  case hh::game::PersonState::CheckedOut: return L"Checked out";
  }
  return L"Unknown";
}

void Client::hoverUi(int x, int y) {
  uiSettings.setInputModality(hh::frontend::InputModality::Mouse);
  if (!controlTreeEpoch.current()) {
    if (hoveredButton != -1) {
      hoveredButton = -1;
      SetCursor(LoadCursorW(nullptr, IDC_ARROW));
    }
    return;
  }
  int nextHover = -1;
  for (std::size_t index = 0; index < buttons.size(); ++index) {
    const auto &rect = buttons[index].rect;
    if (x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom) {
      nextHover = static_cast<int>(index);
      break;
    }
  }

  if (nextHover == hoveredButton)
    return;

  hoveredButton = nextHover;
  SetCursor(LoadCursorW(nullptr, hoveredButton >= 0 ? IDC_HAND : IDC_ARROW));
  if (window)
    InvalidateRect(window, nullptr, FALSE);
}

void Client::scrollPanel(int delta) {
  if (delta == 0)
    return;

  const std::size_t count = pageRows(*this);
  if (count == 0)
    return;

  const int maximum =
      count == 0 ? 0 : static_cast<int>(count - 1);
  const int step = pageScrollStep(*this);
  const int next =
      std::clamp(tabScroll + delta * step, 0, maximum);
  if (next == tabScroll)
    return;

  tabScroll = next;
  invalidateUiControls();
  if (window)
    InvalidateRect(window, nullptr, FALSE);
}

void Client::paint(HDC output) {
  objectiveUi.update(ui.snapshot().objectives);
  const std::size_t currentPageRows = pageRows(*this);
  if (currentPageRows == 0) {
    tabScroll = 0;
  } else {
    tabScroll = std::clamp(
        tabScroll, 0, static_cast<int>(currentPageRows - 1));
  }

  HDC dc = CreateCompatibleDC(output);
  HBITMAP bitmap = CreateCompatibleBitmap(output, width, height);
  HGDIOBJ previous = SelectObject(dc, bitmap);
  fill(dc, {0, 0, width, height}, Bg);
  buttons.clear();

  const int uiScale = uiSettings.scalePercent();
  const auto panelLayout = computeFinal07PanelLayout(width, height, uiScale);
  const auto px = [uiScale](int logicalPixels) {
    return final07ScalePixel(logicalPixels, uiScale);
  };
  const int densityScale = panelLayout.densityScalePercent;
  const auto vpx = [densityScale](int logicalPixels) {
    return final07ScalePixel(logicalPixels, densityScale);
  };

  fill(dc, {0, 0, width, HeaderHeight}, Chrome);
  fill(dc, {0, height - FooterHeight, width, height}, Chrome);

  auto button = [&](int x, int y, int w, int h, std::wstring value,
                    std::function<void()> action, bool active = false,
                    ButtonTone tone = ButtonTone::Normal,
                    std::optional<Icon> symbol = std::nullopt) {
    RECT rect{x, y, x + w, y + h};
    const int buttonIndex = static_cast<int>(buttons.size());
    const bool hovered = buttonIndex == hoveredButton;
    const bool chromeButton =
        rect.bottom <= HeaderHeight || rect.top >= height - FooterHeight;
    const bool warningTone = tone == ButtonTone::Warning;
    const bool criticalTone = tone == ButtonTone::Critical;
    const COLORREF toneAccent =
        criticalTone ? Critical : warningTone ? Warning : Accent;
    const COLORREF softTone =
        criticalTone ? CriticalSoft : warningTone ? WarningSoft : AccentSoft;
    const COLORREF idleFill =
        warningTone || criticalTone ? softTone
        : chromeButton              ? ChromeRaised
                                    : Card;
    const COLORREF hoverFill = chromeButton && tone == ButtonTone::Normal
                                   ? ChromeLine
                                   : softTone;
    const COLORREF idleBorder =
        warningTone || criticalTone ? toneAccent
                                    : (chromeButton ? ChromeLine : Line);
    const int radius = px(8);
    draw::roundFill(dc, rect, radius,
                    active ? toneAccent : (hovered ? hoverFill : idleFill));
    // The outline marks the selected button without relying on colour.
    draw::roundFrame(dc, rect, radius,
                     active && chromeButton ? ChromeText
                     : active || hovered    ? toneAccent
                                            : idleBorder,
                     active ? 2.f : 1.f);
    const COLORREF textColor =
        active ? ChromeText
        : warningTone || criticalTone ? toneAccent
        : chromeButton ? ChromeText : Ink;
    const int horizontalPadding = px(3);
    const int buttonTextHeight = std::max(px(13), vpx(16));
    const int verticalPadding = std::max(1, (h - buttonTextHeight) / 2);
    int textX = x + horizontalPadding, textWidth = w - horizontalPadding * 2;
    if (symbol) {
      const int size = std::min(h - px(8), px(20));
      const int iconX = value.empty() ? x + (w - size) / 2 : x + px(8);
      draw::icon(dc, *symbol,
                 {iconX, y + (h - size) / 2, iconX + size, y + (h + size) / 2},
                 textColor);
      textX = iconX + size + px(4);
      textWidth = x + w - px(6) - textX;
    }
    if (!value.empty())
      drawText(dc, small, value, textX, y + verticalPadding,
               std::max(1, textWidth), std::max(1, h - verticalPadding),
               textColor, DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    buttons.push_back({rect, std::move(value), std::move(action), active});
  };

  const auto &gameUi = ui.snapshot();
  const auto &hud = gameUi.hud;

  const int actionGap = px(8);
  const int actionRight = px(22);
  const int alertWidth = px(112);
  const int saveWidth = px(40);
  const int loadWidth = px(40);
  const int actionHeight = px(34);
  const int actionY = px(19);
  const int loadX = width - actionRight - loadWidth;
  const int saveX = loadX - actionGap - saveWidth;
  const int alertsX = saveX - actionGap - alertWidth;

  const int metricLeft = px(212);
  const int metricRight = std::max(metricLeft + px(4), alertsX - px(12));
  const int metricGap = px(8);
  const int metricWidth =
      std::max(1, (metricRight - metricLeft - metricGap * 4) / 5);
  const int brandWidth = std::max(px(120), metricLeft - px(44));

  drawText(dc, title, L"Hotel Haven", px(22), px(20), brandWidth, px(30),
           ChromeText);

  auto metric = [&](int index, Icon symbol, COLORREF color,
                    const std::wstring &labelText,
                    const std::wstring &valueText,
                    std::optional<int> level = std::nullopt,
                    std::function<void()> action = {}) {
    const int x = metricLeft + index * (metricWidth + metricGap);
    RECT surface{x, px(8), x + metricWidth, HeaderHeight - px(23)};
    const int metricButtonIndex =
        action ? static_cast<int>(buttons.size()) : -1;
    const bool hovered =
        metricButtonIndex >= 0 && metricButtonIndex == hoveredButton;
    draw::roundFill(dc, surface, px(12), hovered ? ChromeLine : ChromeRaised);
    // Narrow tiles give up the badge before they give up the number.
    const bool badge = metricWidth >= px(128);
    int textX = x + px(10);
    if (badge) {
      const int radius = px(17);
      const int centerY = (surface.top + surface.bottom) / 2;
      draw::circle(dc, x + px(9) + radius, centerY, radius, color);
      const int half = px(11);
      draw::icon(dc, symbol,
                 {x + px(9) + radius - half, centerY - half,
                  x + px(9) + radius + half, centerY + half},
                 ChromeText);
      textX = x + px(9) + radius * 2 + px(9);
    }
    const int textWidth = std::max(1, x + metricWidth - px(8) - textX);
    drawText(dc, small, labelText, textX, px(12), textWidth, px(18),
             ChromeMuted, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    drawText(dc, metricWidth < px(170) ? normal : number, valueText, textX,
             metricWidth < px(170) ? px(30) : px(26), textWidth, px(28),
             ChromeText, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (level)
      draw::meter(dc, {textX, surface.bottom - px(10), textX + textWidth,
                       surface.bottom - px(5)},
                  *level, ChromeTrack, color);
    if (action)
      buttons.push_back(
          {surface, labelText + L" · " + valueText, std::move(action), false});
  };

  std::wostringstream clock;
  clock << std::setw(2) << std::setfill(L'0') << hud.hour << L":" << std::setw(2)
        << hud.minute;
  const bool compactHud = metricWidth < px(130);
  const auto openPage = [this](Page target) {
    return [this, target] {
      page = target;
      if (target == Page::Finance)
        financeView = FinanceView::Overview;
      tabScroll = 0;
    };
  };
  metric(0, Icon::Finance, Gold, L"Cash",
         compactHud ? compactMoney(hud.cashCents) : money(hud.cashCents),
         std::nullopt, openPage(Page::Finance));
  metric(1, Icon::Room, Sky, L"Rooms filled", permille(hud.occupancyPermille),
         hud.occupancyPermille, openPage(Page::Rooms));
  metric(2, hud.satisfactionPermille >= 450 ? Icon::Smile : Icon::Frown,
         goodness(hud.satisfactionPermille), L"Guest mood",
         permille(hud.satisfactionPermille), hud.satisfactionPermille,
         openPage(Page::Guests));
  metric(3, Icon::Star, Violet, L"Reputation", permille(hud.reputationPermille),
         hud.reputationPermille, openPage(Page::Guests));
  // The bar runs from midnight to midnight.
  metric(4, Icon::Clock, Coral, L"Day " + std::to_wstring(hud.day + 1),
         clock.str(), (hud.hour * 60 + hud.minute) * 1000 / 1440);

  int criticalAlertCount = 0;
  int warningAlertCount = 0;
  for (const auto &alert : alertCenter.active()) {
    criticalAlertCount += alert.severity == AlertSeverity::Critical;
    warningAlertCount += alert.severity == AlertSeverity::Warning;
  }
  const std::wstring alertLabel =
      criticalAlertCount > 0
          ? L"Urgent " + std::to_wstring(criticalAlertCount)
          : warningAlertCount > 0
                ? L"Alerts " + std::to_wstring(warningAlertCount)
                : L"Alerts " + std::to_wstring(hud.alertCount);
  const ButtonTone alertTone =
      criticalAlertCount > 0
          ? ButtonTone::Critical
          : warningAlertCount > 0 ? ButtonTone::Warning : ButtonTone::Normal;
  button(alertsX, actionY, alertWidth, actionHeight, alertLabel,
         [this] {
           page = Page::Alerts;
           tabScroll = 0;
         },
         page == Page::Alerts, alertTone, Icon::Alerts);
  button(saveX, actionY, saveWidth, actionHeight, L"", [this] {
    const auto result = ui.dispatchUiCommand(UiCommand{UiCommandType::SaveGame});
    if (!result.message.empty())
      notice = wide(result.message);
  }, false, ButtonTone::Normal, Icon::Save);
  buttons.back().label = L"Save";
  button(loadX, actionY, loadWidth, actionHeight, L"", [this] {
    const auto result = ui.dispatchUiCommand(UiCommand{UiCommandType::LoadGame});
    if (!result.message.empty())
      notice = wide(result.message);
  }, false, ButtonTone::Normal, Icon::Load);
  buttons.back().label = L"Load";
  drawText(dc, small, L"F5", saveX, actionY + actionHeight + px(2), saveWidth,
           px(16), ChromeMuted, DT_CENTER | DT_SINGLELINE);
  drawText(dc, small, L"F9", loadX, actionY + actionHeight + px(2), loadWidth,
           px(16), ChromeMuted, DT_CENTER | DT_SINGLELINE);

  const int sidebarX = width - SidebarWidth;
  fill(dc, {sidebarX, HeaderHeight, width, height - FooterHeight}, Panel);
  fill(dc, {sidebarX, HeaderHeight, sidebarX + 1, height - FooterHeight}, Line);

  const int navMargin = px(12);
  const int navGap = px(5);
  const int navRowGap = vpx(4);
  const int navHeight = vpx(51);
  const int navWidth =
      std::max(1, (SidebarWidth - navMargin * 2 - navGap * 5) / 6);
  for (int index = 0; index < 12; ++index) {
    const auto target = static_cast<Page>(index);
    const int x = sidebarX + navMargin + (index % 6) * (navWidth + navGap);
    const int top =
        HeaderHeight + vpx(10) + (index / 6) * (navHeight + navRowGap);
    const RECT rect{x, top, x + navWidth, top + navHeight};
    const bool active = page == target;
    const bool hovered = static_cast<int>(buttons.size()) == hoveredButton;
    draw::roundFill(dc, rect, px(10),
                    active ? Accent : (hovered ? AccentSoft : Card));
    draw::roundFrame(dc, rect, px(10), active || hovered ? Accent : Line);
    const int size = vpx(23);
    draw::icon(dc, pageIcon(target),
               {x + (navWidth - size) / 2, top + vpx(5),
                x + (navWidth + size) / 2, top + vpx(5) + size},
               active ? ChromeText : Accent);
    drawText(dc, small, navPageLabel(target), x, top + vpx(30), navWidth,
             vpx(19), active ? ChromeText : Ink,
             DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    const int waiting = criticalAlertCount + warningAlertCount;
    if (target == Page::Alerts && waiting > 0) {
      const int radius = vpx(9);
      const int centerX = x + navWidth - radius - px(2);
      draw::circle(dc, centerX, top + radius + px(2), radius, Critical);
      drawText(dc, small, waiting > 9 ? L"9+" : std::to_wstring(waiting),
               centerX - radius, top + px(2) + vpx(1), radius * 2, radius * 2,
               ChromeText, DT_CENTER | DT_SINGLELINE);
    }
    buttons.push_back({rect, pageLabel(target), openPage(target), active});
  }

  const int left = sidebarX + px(20);
  const int panelWidth = panelLayout.contentWidthPixels;
  const int controlGap = px(12);
  const int halfControlWidth = std::max(1, (panelWidth - controlGap) / 2);
  int y = panelLayout.contentTopPixels;
  const int bottom = panelLayout.contentBottomPixels;

  // Set when a page shows everything it has, so paging controls stay away.
  bool everythingShown = false;
  auto heading = [&](const std::wstring &value) {
    y += vpx(4);
    drawText(dc, title, value, left, y, panelWidth,
             std::max(px(24), vpx(32)), Ink,
             DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    y += std::max(px(30), vpx(40));
  };
  auto paragraph = [&](const std::wstring &value, int h = 48,
                       COLORREF color = Ink) {
    // Text is never cut mid-line: a note grows when it wraps further.
    RECT measured{0, 0, panelWidth, 0};
    SelectObject(dc, normal);
    DrawTextW(dc, value.c_str(), -1, &measured,
              DT_LEFT | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
    const int paragraphHeight =
        std::max({px(18), vpx(h), static_cast<int>(measured.bottom)});
    const int advance = paragraphHeight + vpx(9);
    if (y + paragraphHeight > bottom) {
      y = bottom;
      return;
    }
    drawText(dc, normal, value, left, y, panelWidth, paragraphHeight, color);
    y = std::min(bottom, y + advance);
  };
  auto label = [&](const std::wstring &name, const std::wstring &value) {
    const int keyWidth = std::min(px(174), std::max(px(110), panelWidth / 2));
    const int labelHeight = std::max(px(16), vpx(24));
    const int advance = std::max(px(18), vpx(28));
    if (y + labelHeight > bottom) {
      y = bottom;
      return;
    }
    drawText(dc, small, name, left, y, keyWidth, labelHeight, Muted,
             DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (const auto level = percentPermille(value); level && name != L"UI scale") {
      const int valueWidth = px(58);
      const int middle = y + labelHeight / 2 - px(1);
      // For fatigue a long bar is bad news; for everything else it is good.
      draw::meter(dc, {left + keyWidth, middle - px(4),
                       left + panelWidth - valueWidth, middle + px(4)},
                  *level, Track,
                  goodness(name == L"Fatigue" ? 1000 - *level : *level));
    }
    drawText(dc, normal, value, left + keyWidth, y,
             std::max(1, panelWidth - keyWidth), labelHeight, Ink,
             DT_RIGHT | DT_SINGLELINE | DT_END_ELLIPSIS);
    y = std::min(bottom, y + advance);
  };
  // A tinted note for something that needs attention.
  auto callout = [&](const std::wstring &value, int h, COLORREF color,
                     COLORREF soft, Icon symbol = Icon::Alerts) {
    const int height = std::max(px(24), vpx(h));
    if (y + height > bottom) {
      y = bottom;
      return;
    }
    draw::roundFill(dc, {left, y, left + panelWidth, y + height}, px(10), soft);
    const int size = vpx(18);
    draw::icon(dc, symbol, {left + px(9), y + (height - size) / 2,
                            left + px(9) + size, y + (height + size) / 2},
               color);
    const int textX = left + px(18) + size;
    const int textWidth = left + panelWidth - px(8) - textX;
    RECT measured{0, 0, textWidth, 0};
    SelectObject(dc, small);
    DrawTextW(dc, value.c_str(), -1, &measured,
              DT_LEFT | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
    const int textHeight = std::min(height, static_cast<int>(measured.bottom));
    drawText(dc, small, value, textX, y + (height - textHeight) / 2, textWidth,
             textHeight, color, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
    y = std::min(bottom, y + height + vpx(7));
  };
  // One thing in a list: what it is, how it is doing, and a level if it has one.
  constexpr int cardStep = 61;
  auto card = [&](const CardLook &look, std::function<void()> action,
                  bool active) {
    const RECT rect{left, y, left + panelWidth, y + vpx(54)};
    const bool hovered = static_cast<int>(buttons.size()) == hoveredButton;
    draw::roundFill(dc, rect, px(12), active || hovered ? AccentSoft : Card);
    draw::roundFrame(dc, rect, px(12), active || hovered ? Accent : Line,
                     active ? 2.f : 1.f);
    const int radius = vpx(17);
    const int centerX = left + px(9) + radius, centerY = y + vpx(27);
    draw::circle(dc, centerX, centerY, radius, look.color);
    const int half = vpx(11);
    draw::icon(dc, look.icon, {centerX - half, centerY - half, centerX + half,
                               centerY + half}, ChromeText);
    const int textX = centerX + radius + px(10);
    const int right = left + panelWidth - px(11);
    const int statusWidth = look.status.empty() ? 0 : px(98);
    drawText(dc, normal, look.title, textX, y + vpx(6),
             std::max(1, right - textX - statusWidth), vpx(22), Ink,
             DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (statusWidth)
      drawText(dc, small, look.status, right - statusWidth, y + vpx(8),
               statusWidth, vpx(18), Muted,
               DT_RIGHT | DT_SINGLELINE | DT_END_ELLIPSIS);
    const int meterWidth = look.meter ? px(66) : 0;
    drawText(dc, small, look.detail, textX, y + vpx(29),
             std::max(1, right - textX - meterWidth - px(6)), vpx(18), Muted,
             DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
    if (look.meter)
      draw::meter(dc, {right - meterWidth, y + vpx(35), right, y + vpx(42)},
                  *look.meter, Track, goodness(*look.meter));
    buttons.push_back({rect, look.title, std::move(action), active});
    y += vpx(cardStep);
  };
  auto separator = [&] {
    if (y >= bottom)
      return;
    fill(dc, {left, y, left + panelWidth, y + 1}, Line);
    y = std::min(bottom, y + vpx(15));
  };
  auto fullButton = [&](std::wstring value, std::function<void()> action,
                        bool active = false,
                        ButtonTone tone = ButtonTone::Normal) {
    const int controlHeight = std::max(px(24), vpx(32));
    const int advance = std::max(px(28), vpx(39));
    if (y + controlHeight > bottom) {
      y = bottom;
      return;
    }
    button(left, y, panelWidth, controlHeight, std::move(value),
           std::move(action), active, tone);
    y = std::min(bottom, y + advance);
  };

  if (page == Page::Build) {
    heading(L"Build");
    if (bottom - y >= vpx(420)) {
      paragraph(L"Pick something, move it over the hotel to check it fits, then click to build.", 38);
    } else if (bottom - y >= vpx(300)) {
      paragraph(L"Pick an item, then click the hotel to build.", 36, Muted);
    }

    struct VisibleBuildTool {
      Tool tool;
      const hh::frontend::BuildCatalogItem *item;
    };
    std::vector<std::string> buildCategories;
    std::vector<VisibleBuildTool> visibleTools;
    visibleTools.reserve(gameUi.buildCatalog.size());
    for (const auto &item : gameUi.buildCatalog) {
      const auto mappedTool = liveBuildTool(item.id);
      if (!mappedTool)
        continue;
      if (std::find(buildCategories.begin(), buildCategories.end(),
                    item.category) == buildCategories.end())
        buildCategories.push_back(item.category);
      if (buildCategoryFilter.empty() || item.category == buildCategoryFilter)
        visibleTools.push_back({*mappedTool, &item});
    }

    const bool filterStillExists =
        buildCategoryFilter.empty() ||
        std::find(buildCategories.begin(), buildCategories.end(),
                  buildCategoryFilter) != buildCategories.end();
    if (!filterStillExists) {
      buildCategoryFilter.clear();
      tabScroll = 0;
      visibleTools.clear();
      for (const auto &item : gameUi.buildCatalog) {
        const auto mappedTool = liveBuildTool(item.id);
        if (mappedTool)
          visibleTools.push_back({*mappedTool, &item});
      }
    }

    const int categoryButtonHeight = std::max(px(22), vpx(30));
    button(left, y, panelWidth, categoryButtonHeight,
           L"Showing: " +
               (buildCategoryFilter.empty() ? std::wstring(L"everything")
                                            : wide(buildCategoryFilter)),
           [this, buildCategories] {
             if (buildCategories.empty()) {
               buildCategoryFilter.clear();
               tabScroll = 0;
               return;
             }
             if (buildCategoryFilter.empty()) {
               buildCategoryFilter = buildCategories.front();
             } else {
               const auto current =
                   std::find(buildCategories.begin(), buildCategories.end(),
                             buildCategoryFilter);
               if (current == buildCategories.end() ||
                   std::next(current) == buildCategories.end())
                 buildCategoryFilter.clear();
               else
                 buildCategoryFilter = *std::next(current);
             }
             tabScroll = 0;
             tool = Tool::Inspect;
             buildPreview = {};
             previewValid = false;
             ghost.reset();
             notice = buildCategoryFilter.empty()
                          ? L"Showing all construction items."
                          : L"Build category changed.";
           },
           !buildCategoryFilter.empty());
    y += std::max(px(28), vpx(39));

    const int buildRowHeight = vpx(49);
    const int buildButtonHeight = std::max(px(30), vpx(43));
    const int buildColumns = panelLayout.buildColumns;
    const int buildColumnWidth =
        std::max(1, (panelWidth - controlGap * (buildColumns - 1)) /
                         buildColumns);
    const int buildDetailReserve =
        buildPreview.requestId != 0
            ? vpx(150)
            : (tool == Tool::Inspect ? vpx(105) : vpx(120));
    const int rotateReserve = toolRotates(tool) ? vpx(39) : 0;
    const int gridHeight =
        std::max(buildRowHeight,
                 bottom - buildDetailReserve - rotateReserve - y);
    const int visibleRows = std::max(1, gridHeight / buildRowHeight);
    const std::size_t visibleToolSlots = static_cast<std::size_t>(
        std::max(1, visibleRows * buildColumns - 1));
    const std::size_t buildStart =
        std::min(static_cast<std::size_t>(std::max(0, tabScroll)),
                 visibleTools.size());
    const std::size_t displayedTools =
        std::min(visibleToolSlots, visibleTools.size() - buildStart);

    auto toolCard = [&](int x, int top, Icon symbol, const std::wstring &name,
                        const std::wstring &price, std::function<void()> action,
                        bool active) {
      const RECT rect{x, top, x + buildColumnWidth, top + buildButtonHeight};
      const bool hovered = static_cast<int>(buttons.size()) == hoveredButton;
      draw::roundFill(dc, rect, px(10),
                      active ? Accent : (hovered ? AccentSoft : Card));
      draw::roundFrame(dc, rect, px(10), active || hovered ? Accent : Line);
      const int size = std::min(px(24), buildButtonHeight - px(12));
      const int middle = top + buildButtonHeight / 2;
      draw::icon(dc, symbol, {x + px(8), middle - size / 2, x + px(8) + size,
                              middle + size / 2},
                 active ? ChromeText : Accent);
      const int textX = x + px(14) + size;
      const int textWidth = std::max(1, x + buildColumnWidth - px(4) - textX);
      drawText(dc, small, name, textX, middle - vpx(17), textWidth, vpx(18),
               active ? ChromeText : Ink,
               DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
      drawText(dc, small, price, textX, middle, textWidth, vpx(18),
               active ? ChromeText : Muted,
               DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);
      buttons.push_back({rect, name, std::move(action), active});
    };
    toolCard(left, y, Icon::Views, L"Inspect", L"Look around", [this] {
      tool = Tool::Inspect;
      buildPreview = {};
      previewValid = false;
      ghost.reset();
      refreshUi();
      notice = L"Inspection tool selected.";
    }, tool == Tool::Inspect);

    for (std::size_t localIndex = 0; localIndex < displayedTools; ++localIndex) {
      const std::size_t slot = localIndex + 1;
      const int row = static_cast<int>(slot / static_cast<std::size_t>(buildColumns));
      const int column =
          static_cast<int>(slot % static_cast<std::size_t>(buildColumns));
      const auto &visible = visibleTools[buildStart + localIndex];
      const auto mappedTool = visible.tool;
      const auto *item = visible.item;
      toolCard(left + column * (buildColumnWidth + controlGap),
             y + row * buildRowHeight, toolIcon(mappedTool), wide(item->name),
             item->costCents == 0 ? std::wstring(L"Free")
                                  : price(item->costCents),
             [this, mappedTool] {
               tool = mappedTool;
               buildPreview = {};
               previewValid = false;
               ghost.reset();
               refreshUi();
               notice = L"Move over the world to validate placement.";
             },
             tool == mappedTool);
    }

    const std::size_t slotCount = displayedTools + 1;
    const int usedRows = std::max(
        1, static_cast<int>((slotCount + static_cast<std::size_t>(buildColumns) - 1) /
                            static_cast<std::size_t>(buildColumns)));
    y += usedRows * buildRowHeight;

    if (visibleTools.size() > visibleToolSlots) {
      const std::size_t step = visibleToolSlots;
      button(left, y, halfControlWidth, std::max(px(22), vpx(30)),
             L"Back", [this, step] {
               tabScroll = std::max(0, tabScroll - static_cast<int>(step));
             });
      button(left + halfControlWidth + controlGap, y, halfControlWidth,
             std::max(px(22), vpx(30)), L"More",
             [this, step, total = visibleTools.size()] {
               const int maximumStart =
                   total <= step ? 0 : static_cast<int>(total - step);
               tabScroll =
                   std::min(maximumStart, tabScroll + static_cast<int>(step));
             });
      y += std::max(px(28), vpx(39));
    }
    separator();

    if (toolRotates(tool))
      fullButton(wide(rotationText(tool, buildTurns)) + L" · Turn [R]", [this] {
        const auto result =
            ui.dispatchUiCommand(UiCommand{UiCommandType::BuildRotate});
        if (!result.message.empty())
          notice = wide(result.message);
      });

    if (buildPreview.requestId == 0) {
      paragraph(tool == Tool::Inspect
                    ? L"Click rooms and people in the hotel to look at them."
                    : L"Move over the hotel to see whether it fits.",
                52, Muted);
    } else {
      const auto reason =
          explain(buildPreview.reasonCode, buildPreview.reasonText);
      if (buildPreview.valid)
        callout(reason.empty() ? L"Fits here. Click to build." : reason, 44,
                Accent, AccentSoft, Icon::Tick);
      else
        callout(reason.empty() ? L"This does not fit here." : reason, 44,
                Critical, CriticalSoft);
      if (y + vpx(38) < bottom)
        fullButton(L"Stop building", [this] {
          const auto result =
              ui.dispatchUiCommand(UiCommand{UiCommandType::BuildCancel});
          if (!result.message.empty())
            notice = wide(result.message);
        }, false, ButtonTone::Warning);
    }
  } else if (page == Page::Rooms || page == Page::Guests || page == Page::Staff ||
             page == Page::Supplies) {
    heading(page == Page::Rooms    ? L"Rooms"
            : page == Page::Guests ? L"Guests"
            : page == Page::Staff  ? L"Staff & departments"
                                   : L"Stock & jobs");
    const auto matching = pageEntities(*this, page);
    const auto selectedEntity = std::find_if(gameUi.entities.begin(), gameUi.entities.end(),
        [this](const auto &entity) { return entity.id == selected; });
    if (selectedEntity != gameUi.entities.end() &&
        belongs(page, selectedEntity->kind)) {
      const int inspectorListReserve =
          matching.size() > 1 ? vpx(140) : vpx(20);
      const int detailBottom =
          std::max(y + vpx(56), bottom - inspectorListReserve);

      card(cardLook(*this, *selectedEntity), [this] {
        selected = 0;
        ui.openInspector(0);
        refreshUi();
      }, true);
      const bool departmentInspector =
          page == Page::Staff &&
          selectedEntity->kind == InspectorKind::Department;
      if (departmentInspector && detailBottom - y >= vpx(80)) {
        paragraph(L"Who runs this department?", 20, Muted);
      }
      if (departmentInspector && y + vpx(38) < detailBottom) {
        const auto departments = simulation.departments();
        const auto department = std::find_if(
            departments.begin(), departments.end(),
            [&](const auto &value) {
              return value.name == selectedEntity->title;
            });
        if (department != departments.end()) {
          const auto departmentId = department->id;
          if (department->managerId != 0 &&
              y + vpx(38) < detailBottom) {
            fullButton(L"Clear current manager", [this, departmentId] {
              const auto result = ui.dispatchUiCommand(
                  UiCommand{UiCommandType::AssignDepartmentManager, 0,
                            static_cast<std::int64_t>(departmentId)});
              notice =
                  result.message.empty()
                      ? (result.ok ? L"Department manager cleared."
                                   : L"Manager change rejected.")
                      : wide(result.message);
              refreshUi();
            });
          }
          for (const auto candidateId : department->directReports) {
            if (y + vpx(38) >= detailBottom)
              break;
            const auto person = std::find_if(
                snapshot.people.begin(), snapshot.people.end(),
                [&](const auto &value) { return value.id == candidateId; });
            const auto candidateName =
                person == snapshot.people.end()
                    ? std::to_wstring(candidateId)
                    : wide(person->name);
            fullButton(
                L"Assign " + candidateName + L" as manager",
                [this, departmentId, candidateId] {
                  const auto result = ui.dispatchUiCommand(
                      UiCommand{UiCommandType::AssignDepartmentManager,
                                candidateId,
                                static_cast<std::int64_t>(departmentId)});
                  notice =
                      result.message.empty()
                          ? (result.ok ? L"Department manager assigned."
                                       : L"Manager change rejected.")
                          : wide(result.message);
                  refreshUi();
                });
          }
        }
      }

      // What went wrong and what can be done about it comes first: a long list
      // of facts must never push either off the panel.
      for (const auto &diagnostic : selectedEntity->diagnostics) {
        if (y + vpx(42) >= detailBottom)
          break;
        callout(explain(diagnostic.code, diagnostic.message), 38, Warning,
                WarningSoft,
                diagnostic.code == "ROOM_INCOMPLETE" ? Icon::Build
                                                     : Icon::Alerts);
      }
      for (const auto &action : selectedEntity->actions) {
        if (y + vpx(38) >= detailBottom)
          break;
        fullButton(wide(action.label), [this, command = action.command] {
          const auto result = ui.dispatchUiCommand(command);
          if (!result.message.empty())
            notice = wide(result.message);
          refreshUi();
        });
      }
      for (const auto &field : selectedEntity->fields) {
        if (y + vpx(28) >= detailBottom)
          break;
        label(wide(field.label), wide(field.value));
      }



      if (y < detailBottom)
        separator();
    } else {
      if (!matching.empty())
        paragraph(page == Page::Rooms    ? L"Choose a room to see it up close."
                  : page == Page::Guests ? L"Choose a guest to see how they feel."
                  : page == Page::Staff  ? L"Choose someone to see how they are doing."
                                         : L"Choose a job to see what is holding it up.",
                  24, Muted);
    }
    std::size_t index = static_cast<std::size_t>(tabScroll);
    for (; index < matching.size() && y + vpx(cardStep) < bottom; ++index) {
      const auto *entity = matching[index];
      if (entity->id == selected)
        continue;
      card(cardLook(*this, *entity), [this, id = entity->id] {
        const auto result = ui.dispatchUiCommand(UiCommand{UiCommandType::OpenInspector, id});
        if (!result.message.empty()) notice = wide(result.message);
      }, false);
    }
    everythingShown = tabScroll == 0 && index >= matching.size();
    if (matching.empty()) paragraph(page == Page::Guests ? L"No guests yet. Press play and they will start to arrive." : L"Nothing here yet.", 54, Muted);
  } else if (page == Page::Operations) {
    heading(L"Tasks & service");
    const auto &ops = operationsDashboard.snapshot();
    const bool compactOperations =
        panelLayout.contentHeightPixels < vpx(520);

    if (compactOperations) {
      label(L"Staff active / scheduled",
            std::to_wstring(ops.activeStaff) + L" / " +
                std::to_wstring(ops.scheduledStaff));
      label(L"Cleaning / repairs / service",
            std::to_wstring(ops.housekeepingBacklog) + L" / " +
                std::to_wstring(ops.engineeringOpenOrders) + L" / " +
                permille(ops.serviceLevelPermille));
    } else {
      label(L"Staff rostered / working",
            std::to_wstring(ops.scheduledStaff) + L" / " +
                std::to_wstring(ops.activeStaff));
      label(L"Tired / on a break",
            std::to_wstring(ops.fatiguedStaff) + L" / " +
                std::to_wstring(ops.onBreakStaff));
      label(L"Rooms to clean", std::to_wstring(ops.housekeepingBacklog));
      label(L"Clean linen", std::to_wstring(ops.cleanLinenUnits));
      label(L"Deliveries / stuck",
            std::to_wstring(ops.incomingOrders) + L" / " +
                std::to_wstring(ops.blockedInventoryMoves));
      label(L"Repairs waiting", std::to_wstring(ops.engineeringOpenOrders));
      label(L"Room service / kitchen",
            std::to_wstring(ops.roomServiceQueue) + L" / " +
                std::to_wstring(ops.foodTickets));
      label(L"Events", std::to_wstring(ops.eventCount));
      label(L"Amenities in use",
            std::to_wstring(ops.amenityCapacityUsed) + L" / " +
                std::to_wstring(ops.amenityCapacityTotal));
      label(L"Service level", permille(ops.serviceLevelPermille));
    }
    separator();

    constexpr std::array<const wchar_t *, 9> filterNames{
        L"All", L"Staffing", L"Housekeeping", L"Laundry", L"Logistics",
        L"Engineering", L"F&B", L"Amenities", L"Events"};
    const int operationControlHeight = std::max(px(24), vpx(32));
    button(left, y, halfControlWidth, operationControlHeight,
           L"Filter · " +
               std::wstring(filterNames[static_cast<std::size_t>(operationsFilter)]),
           [this] {
             operationsFilter = (operationsFilter + 1) % 9;
             tabScroll = 0;
           },
           operationsFilter != 0);
    button(left + halfControlWidth + controlGap, y, halfControlWidth,
           operationControlHeight,
           L"Sort · " + operationSortLabel(operationsSort),
           [this] {
             using hh::frontend::OperationSort;
             operationsSort =
                 operationsSort == OperationSort::SchedulerOrder
                     ? OperationSort::PriorityHighFirst
                     : operationsSort == OperationSort::PriorityHighFirst
                           ? OperationSort::OldestFirst
                           : OperationSort::SchedulerOrder;
             tabScroll = 0;
           },
           operationsSort != hh::frontend::OperationSort::SchedulerOrder);
    y += std::max(px(28), vpx(39));
    separator();

    auto drawOperation = [&](const auto &row) {
      if (compactOperations) {
        if (y + vpx(52) >= bottom)
          return false;
        std::wstring summary = wide(row.name) + L" · " + wide(row.state);
        if (!row.reasonCode.empty())
          summary += L" · " + plainCode(row.reasonCode);
        paragraph(summary, 36, row.reasonCode.empty() ? Ink : Warning);
        separator();
        return true;
      }

      if (y + vpx(82) >= bottom)
        return false;
      paragraph(wide(row.name) + L" · " + wide(row.state), 24);
      if (!row.reasonCode.empty())
        paragraph(plainCode(row.reasonCode), 24, Warning);
      separator();
      return true;
    };

    const auto rows = operationsDashboard.filteredWindow(
        operationFilter(operationsFilter), operationsSort,
        static_cast<std::size_t>(tabScroll), 128);
    bool anyRows = false;
    for (const auto &row : rows) {
      if (!drawOperation(row))
        break;
      anyRows = true;
    }
    if (!anyRows)
      paragraph(L"Nothing waiting here.", 36, Muted);
  } else if (page == Page::Finance) {
    heading(L"Money");
    const auto &economy = gameUi.economy;
    const auto &kpi = economy.kpis;
    constexpr std::array<const wchar_t *, 5> financeLabels{
        L"Today", L"Revenue", L"Market", L"Controls", L"Risk"};
    const int financeGap = px(5);
    const int financeWidth =
        std::max(1, (panelWidth - financeGap * 4) /
                         static_cast<int>(financeLabels.size()));
    for (std::size_t index = 0; index < financeLabels.size(); ++index) {
      button(left + static_cast<int>(index) * (financeWidth + financeGap), y,
             financeWidth, std::max(px(22), vpx(29)), financeLabels[index],
             [this, index] {
               financeView = static_cast<FinanceView>(index);
               tabScroll = 0;
             },
             static_cast<std::size_t>(financeView) == index);
    }
    y += std::max(px(28), vpx(39));
    separator();

    std::size_t financeCursor = 0;
    auto financeParagraph = [&](const std::wstring &value, int h,
                                COLORREF color) {
      const std::size_t row = financeCursor++;
      if (row < static_cast<std::size_t>(std::max(0, tabScroll)))
        return;
      if (y + vpx(h) >= bottom)
        return;
      paragraph(value, h, color);
    };
    auto financeLabel = [&](const std::wstring &name,
                            const std::wstring &value) {
      const std::size_t row = financeCursor++;
      if (row < static_cast<std::size_t>(std::max(0, tabScroll)))
        return;
      if (y + vpx(28) >= bottom)
        return;
      label(name, value);
    };
    auto fields = [&](const std::wstring &name, const auto &values) {
      if (values.empty())
        return;
      financeParagraph(name, 22, Muted);
      for (const auto &field : values)
        financeLabel(wide(field.label), wide(field.value));
    };
    auto dispatchFinance = [&](auto command, const std::wstring &unavailable) {
      if (!command) {
        notice = unavailable;
        return;
      }
      const auto result = ui.dispatchUiCommand(*command);
      economyDashboard.applyCommandResult(result);
      notice = result.message.empty()
                   ? (result.ok ? L"Finance change applied." : L"Finance change rejected.")
                   : wide(result.message);
      refreshUi();
    };

    switch (financeView) {
    case FinanceView::Overview:
      financeLabel(L"Filled today", permille(kpi.todayOccupancyPermille));
      financeLabel(L"Last 7 / 30 days",
                   permille(kpi.sevenDayOccupancyPermille) + L" / " +
                       permille(kpi.thirtyDayOccupancyPermille));
      financeLabel(L"Average nightly rate", money(kpi.adrCents));
      financeLabel(L"Per room: stay / all",
                   money(kpi.revParCents) + L" / " + money(kpi.trevParCents));
      financeLabel(L"Operating profit", money(kpi.gopCents));
      financeLabel(L"Rooms / all revenue",
                   money(kpi.roomRevenueCents) + L" / " +
                       money(kpi.totalRevenueCents));
      financeLabel(L"Labor / utilities",
                   money(kpi.laborCostCents) + L" / " +
                       money(kpi.utilitiesCostCents));
      financeLabel(L"Food cost", money(kpi.foodCostCents));
      financeLabel(L"Cash", money(kpi.cashCents));
      financeLabel(L"Cash runway",
                   kpi.cashRunwayDays == 0 && kpi.cashCents > 0
                       ? std::wstring(L"Not known yet")
                       : std::to_wstring(kpi.cashRunwayDays) + L" days");
      break;
    case FinanceView::Revenue:
      fields(L"Department contribution", economy.departmentContribution);
      fields(L"Booking pace", economy.bookingPace);
      fields(L"Cancellations / no-shows", economy.cancellationAndNoShow);
      fields(L"Channel mix", economy.channelMix);
      fields(L"Future rates", economy.futureRateCalendar);
      if (economy.departmentContribution.empty() && economy.bookingPace.empty() &&
          economy.futureRateCalendar.empty())
        paragraph(L"No revenue diagnostics are available yet.", 44, Muted);
      break;
    case FinanceView::Market:
      fields(L"Competitors", economy.competitors);
      fields(L"Demand by segment", economy.demandBySegment);
      if (economy.competitors.empty() && economy.demandBySegment.empty())
        paragraph(L"No market comparison data is available yet.", 44, Muted);
      break;
    case FinanceView::Controls: {
      const bool compactFinanceControls =
          panelLayout.contentHeightPixels < vpx(480);
      const int financeControlTabHeight = std::max(px(24), vpx(32));
      button(left, y, halfControlWidth, financeControlTabHeight, L"Pricing",
             [this] {
               financeControlView = FinanceControlView::Pricing;
               tabScroll = 0;
             },
             financeControlView == FinanceControlView::Pricing);
      button(left + halfControlWidth + controlGap, y, halfControlWidth,
             financeControlTabHeight, L"Overbooking", [this] {
               financeControlView = FinanceControlView::Overbooking;
               tabScroll = 0;
             },
             financeControlView == FinanceControlView::Overbooking);
      y += std::max(px(28), vpx(39));
      separator();

      if (!compactFinanceControls) {
        paragraph(
            financeControlView == FinanceControlView::Pricing
                ? L"Adjust the active room-rate rule. Changes use the existing pricing policy."
                : L"Adjust the standard-room overbooking allowance. Other policy fields are read-only.",
            44, Muted);
      }

      if (financeControlView == FinanceControlView::Pricing) {
        if (economy.pricingRules.empty()) {
          paragraph(L"No pricing rule is available to adjust.", 34, Muted);
          break;
        }

        financeRuleIndex =
            std::min(financeRuleIndex, economy.pricingRules.size() - 1);
        const auto &rule = economy.pricingRules[financeRuleIndex];
        const std::wstring ruleSelector =
            compactFinanceControls
                ? L"Rule " + std::to_wstring(financeRuleIndex + 1) + L" / " +
                      std::to_wstring(economy.pricingRules.size()) + L" · " +
                      wide(rule.roomCategory) + L" · " + money(rule.rateCents)
                : L"Pricing rule " + std::to_wstring(financeRuleIndex + 1) +
                      L" / " + std::to_wstring(economy.pricingRules.size());
        fullButton(ruleSelector, [this, count = economy.pricingRules.size()] {
          financeRuleIndex = (financeRuleIndex + 1) % count;
        });

        if (!compactFinanceControls) {
          label(L"Category", wide(rule.roomCategory));
          label(L"Days", std::to_wstring(rule.startDay) + L"–" +
                             std::to_wstring(rule.endDay));
          label(L"Rate", money(rule.rateCents));
        }

        if (y + vpx(38) < bottom) {
          const int controlHeight = std::max(px(24), vpx(32));
          button(left, y, halfControlWidth, controlHeight, L"Rate − $5",
                 [this, dispatchFinance] {
                   dispatchFinance(
                       economyDashboard.adjustPricingRuleCommand(
                           financeRuleIndex, -500),
                       L"This pricing rule cannot be reduced safely.");
                 });
          button(left + halfControlWidth + controlGap, y, halfControlWidth,
                 controlHeight, L"Rate + $5", [this, dispatchFinance] {
                   dispatchFinance(
                       economyDashboard.adjustPricingRuleCommand(
                           financeRuleIndex, 500),
                       L"This pricing rule cannot be increased safely.");
                 });
          y += std::max(px(28), vpx(39));
        }
      } else {
        if (economy.overbookingPolicies.empty()) {
          paragraph(L"No overbooking policy is available.", 34, Muted);
          break;
        }

        financeOverbookingIndex = std::min(
            financeOverbookingIndex, economy.overbookingPolicies.size() - 1);
        const auto &policy =
            economy.overbookingPolicies[financeOverbookingIndex];
        const std::wstring policySelector =
            compactFinanceControls
                ? L"Policy " + std::to_wstring(financeOverbookingIndex + 1) +
                      L" / " +
                      std::to_wstring(economy.overbookingPolicies.size()) +
                      L" · " + wide(policy.roomCategory) + L" · +" +
                      std::to_wstring(policy.allowance)
                : L"Overbooking " +
                      std::to_wstring(financeOverbookingIndex + 1) + L" / " +
                      std::to_wstring(economy.overbookingPolicies.size());
        fullButton(
            policySelector,
            [this, count = economy.overbookingPolicies.size()] {
              financeOverbookingIndex =
                  (financeOverbookingIndex + 1) % count;
            });

        if (!compactFinanceControls) {
          label(L"Category", wide(policy.roomCategory));
          label(L"Allowance", std::to_wstring(policy.allowance));
          label(L"Relocation", money(policy.relocationCompensationCents));
          label(L"Days", std::to_wstring(policy.startDay) + L"–" +
                             std::to_wstring(policy.endDay));
        }

        if (policy.roomCategory == "standard" && y + vpx(38) < bottom) {
          const int controlHeight = std::max(px(24), vpx(32));
          button(left, y, halfControlWidth, controlHeight, L"Allowance − 1",
                 [this, dispatchFinance] {
                   dispatchFinance(
                       economyDashboard.adjustOverbookingCommand(
                           financeOverbookingIndex, -1),
                       L"Overbooking allowance cannot be reduced further.");
                 });
          button(left + halfControlWidth + controlGap, y, halfControlWidth,
                 controlHeight, L"Allowance + 1",
                 [this, dispatchFinance] {
                   dispatchFinance(
                       economyDashboard.adjustOverbookingCommand(
                           financeOverbookingIndex, 1),
                       L"Overbooking allowance cannot be increased safely.");
                 });
          y += std::max(px(28), vpx(39));
        } else if (policy.roomCategory != "standard") {
          paragraph(
              L"This policy is read-only here. Choose the standard-room policy to change its allowance.",
              compactFinanceControls ? 28 : 44, Muted);
        }
      }
      break;
    }
    case FinanceView::Risk:
      fields(L"Debt schedule", economy.debtSchedule);
      for (const auto &diagnostic : economy.financingDiagnostics)
        financeParagraph(explain(diagnostic.code, diagnostic.message),
                         36, Warning);
      fields(L"Active campaigns", economy.campaigns);
      fields(L"Accepted contracts", economy.contracts);
      if (economy.debtSchedule.empty() && economy.financingDiagnostics.empty() &&
          economy.campaigns.empty() && economy.contracts.empty())
        paragraph(L"No financing or commercial-risk data is available yet.", 44,
                  Muted);
      break;
    }
  } else if (page == Page::Alerts) {
    heading(L"Alerts");
    const auto &alerts = alertCenter.active();
    if (alerts.empty())
      callout(L"All clear. Nothing needs your attention.", 44, Accent,
              AccentSoft, Icon::Tick);
    if (selectedAlertId != 0) {
      const auto chain = alertCenter.causalChain(selectedAlertId);
      const int chainBottom = std::max(
          y + vpx(48), bottom - (alerts.size() > 1 ? vpx(150) : vpx(100)));
      if (!chain.empty())
        paragraph(L"What led to this", 20, Muted);
      for (const auto &alert : chain) {
        if (y + vpx(44) >= chainBottom)
          break;
        callout(explain(alert.reasonCode, alert.message), 38,
                alertColor(alert.severity),
                alert.severity == AlertSeverity::Critical  ? CriticalSoft
                : alert.severity == AlertSeverity::Warning ? WarningSoft
                                                           : AccentSoft);
      }
      if (!chain.empty())
        separator();
    }
    std::size_t index = static_cast<std::size_t>(tabScroll);
    for (; index < alerts.size() && y + vpx(92) < bottom; ++index) {
      const auto &alert = alerts[index];
      const COLORREF color = alertColor(alert.severity);
      const RECT rect{left, y, left + panelWidth, y + vpx(86)};
      draw::roundFill(dc, rect, px(12), Card);
      draw::roundFrame(dc, rect, px(12), color);
      const int radius = vpx(14), centerX = left + px(10) + radius,
                centerY = y + vpx(24);
      draw::circle(dc, centerX, centerY, radius, color);
      draw::icon(dc, Icon::Alerts, {centerX - vpx(9), centerY - vpx(9),
                                    centerX + vpx(9), centerY + vpx(9)},
                 ChromeText);
      const int textX = centerX + radius + px(10);
      drawText(dc, small,
               (alert.severity == AlertSeverity::Critical  ? L"Urgent: "
                : alert.severity == AlertSeverity::Warning ? L"Needs attention: "
                                                           : L"For information: ") +
                   explain(alert.reasonCode, alert.message),
               textX, y + vpx(8), left + panelWidth - px(8) - textX, vpx(36),
               Ink, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);
      const int actionTop = y + vpx(50), actionWidth = (panelWidth - px(28)) / 2;
      button(left + px(10), actionTop, actionWidth, vpx(28), L"Show me",
             [this, id = alert.id] {
               const auto command = alertCenter.navigationFor(id);
               if (!command) {
                 notice = L"There is nothing to show for this one.";
                 return;
               }
               const auto result = ui.dispatchUiCommand(*command);
               if (!result.message.empty())
                 notice = wide(result.message);
             });
      button(left + px(18) + actionWidth, actionTop, actionWidth, vpx(28),
             L"Why?",
             [this, id = alert.id] {
               selectedAlertId = selectedAlertId == id ? 0 : id;
               tabScroll = 0;
             },
             selectedAlertId == alert.id);
      y += vpx(93);
    }
    everythingShown = tabScroll == 0 && index >= alerts.size();
    if (const auto resolved = alertCenter.resolvedHistory().size();
        resolved > 0 && y + vpx(24) < bottom)
      paragraph(std::to_wstring(resolved) + L" sorted out so far", 20, Muted);
  } else if (page == Page::Objectives) {
    heading(L"Goals");
    fullButton(objectiveUi.minimized() ? L"Expand guidance" : L"Minimize guidance", [this] { objectiveUi.setMinimized(!objectiveUi.minimized()); });
    if (!objectiveUi.minimized()) {
      const auto &items = objectiveUi.items();
      for (std::size_t index = static_cast<std::size_t>(tabScroll); index < items.size() && y + vpx(92) < bottom; ++index) {
        const auto &objective = items[index];
        paragraph((objective.complete ? L"Done: " : L"") + wide(objective.title), 24, objective.complete ? Accent : Ink);
        label(L"Progress", std::to_wstring(objective.current) + L" / " + std::to_wstring(objective.target));
        if (!objective.reasonCode.empty()) paragraph(explain(objective.reasonCode, objective.reasonText), 34, Warning);
        if (objective.dismissible && y + vpx(38) < bottom) fullButton(L"Dismiss guidance", [this, id = objective.id] { if (!objectiveUi.dismiss(id)) notice = L"Guidance cannot be dismissed."; });
        separator();
      }
      if (items.empty()) {
                paragraph(L"No goals right now. Enjoy running the hotel.", 40, Muted);
      }
    }
  } else if (page == Page::Overlays) {
    heading(L"Map views");
    paragraph(L"Colour the hotel by what you want to check.", 24);
    const auto required = hh::frontend::OverlayModel::requiredDescriptors();
    std::vector<hh::frontend::OverlayDescriptor> descriptors(required.begin(),
                                                             required.end());
    // Views that work today come first.
    std::stable_partition(
        descriptors.begin(), descriptors.end(), [&gameUi](const auto &value) {
          return std::any_of(gameUi.overlays.begin(), gameUi.overlays.end(),
                             [&value](const auto &view) {
                               return view.id == value.id;
                             });
        });
    for (std::size_t index = static_cast<std::size_t>(tabScroll); index < descriptors.size() && y + vpx(40) < bottom; ++index) {
      const auto &descriptor = descriptors[index];
      const auto data = std::find_if(gameUi.overlays.begin(), gameUi.overlays.end(), [&descriptor](const auto &view) { return view.id == descriptor.id; });
      const bool available = data != gameUi.overlays.end();
      fullButton(wide(descriptor.label) + (available ? L"" : L" · no data yet"), [this, id = descriptor.id] {
        const auto result = ui.dispatchUiCommand(UiCommand{UiCommandType::SetOverlay, 0, static_cast<std::int64_t>(id)});
        notice = result.message.empty() ? (result.ok ? L"Overlay selected." : L"Overlay unavailable.") : wide(result.message);
      }, managementOverlay == descriptor.id);
      if (managementOverlay == descriptor.id && y + vpx(70) < bottom) {
        label(L"Legend", wide(descriptor.lowSemantic) + L" → " + wide(descriptor.highSemantic));
        label(L"Range / unit", std::to_wstring(descriptor.minValue) + L"–" + std::to_wstring(descriptor.maxValue) + L" " + wide(descriptor.unit));
        if (available && selected != 0) {
          const auto sample = std::find_if(data->samples.begin(), data->samples.end(), [this](const auto &value) { return value.entityId == selected; });
          if (sample != data->samples.end()) label(L"Selected exact", wide(sample->exactText) + L" · " + wide(sample->semanticText));
        }
      }
    }
  } else if (page == Page::Settings) {
    heading(L"Settings");

    const int settingsTabHeight = std::max(px(24), vpx(32));
    button(left, y, halfControlWidth, settingsTabHeight, L"Display", [this] {
      settingsView = SettingsView::Display;
      tabScroll = 0;
      keyBindingEditor.cancel();
    }, settingsView == SettingsView::Display);
    button(left + halfControlWidth + controlGap, y, halfControlWidth,
           settingsTabHeight, L"Controls", [this] {
             settingsView = SettingsView::Controls;
             tabScroll = 0;
           }, settingsView == SettingsView::Controls);
    y += std::max(px(28), vpx(39));
    separator();

    if (settingsView == SettingsView::Display) {
      label(L"UI scale", std::to_wstring(uiSettings.scalePercent()) + L"%");
      const int scaleButtonGap = px(5);
      const int scaleButtonWidth =
          std::max(1, (panelWidth -
                       scaleButtonGap *
                           (static_cast<int>(Final07UiScales.size()) - 1)) /
                          static_cast<int>(Final07UiScales.size()));
      const int scaleButtonHeight = std::max(px(22), vpx(30));
      for (std::size_t index = 0; index < Final07UiScales.size(); ++index) {
        const int value = Final07UiScales[index];
        button(left + static_cast<int>(index) *
                          (scaleButtonWidth + scaleButtonGap),
               y, scaleButtonWidth, scaleButtonHeight,
               std::to_wstring(value) + L"%", [this, value] {
                 if (!uiSettings.setScalePercent(value)) {
                   notice = L"Unsupported UI scale.";
                   return;
                 }
                 notice =
                     saveUiPreferences()
                         ? L"UI scale preference updated."
                         : L"UI scale updated for this session; preference file could not be saved.";
               },
               uiSettings.scalePercent() == value);
      }
      y += std::max(px(28), vpx(39));

      fullButton(
          uiSettings.reducedMotion() ? L"Reduced motion: ON"
                                     : L"Reduced motion: OFF",
          [this] {
            uiSettings.setReducedMotion(!uiSettings.reducedMotion());
            const bool persisted = saveUiPreferences();
            if (!persisted) {
              notice = L"Reduced-motion preference changed for this session; preference file could not be saved.";
            } else {
              notice = uiSettings.reducedMotion()
                           ? L"Reduced motion enabled."
                           : L"Reduced motion disabled.";
            }
          },
          uiSettings.reducedMotion());

      if (y + vpx(28) < bottom)
        label(L"Keyboard focus outline",
              uiSettings.visibleFocusRequired() ? L"Shown"
                                                : L"With keyboard");
      if (y + vpx(48) < bottom)
        paragraph(
            L"These options change how the game looks, never how the hotel runs.",
            40, Muted);
    } else {
      const bool compactControls =
          panelLayout.contentHeightPixels < vpx(430);
      if (!compactControls) {
        paragraph(
            keyBindingEditor.capturing()
                ? L"Press the replacement key, or click the highlighted action to cancel."
                : L"Choose an action, then press its replacement key.",
            34, keyBindingEditor.capturing() ? Warning : Muted);
      } else if (keyBindingEditor.capturing()) {
        paragraph(L"Press a replacement key.", 24, Warning);
      }

      fullButton(L"Reset keyboard bindings", [this] {
        keyBindingEditor.cancel();
        uiSettings.resetKeyboardBindings();
        notice =
            saveUiPreferences()
                ? L"Keyboard bindings reset to defaults."
                : L"Keyboard bindings reset for this session; preference file could not be saved.";
      });

      const auto pendingBinding = keyBindingEditor.pendingAction();
      const int bindingGap = px(12);
      const int bindingWidth = (panelWidth - bindingGap) / 2;
      const int bindingHeight = std::max(px(22), vpx(30));
      const int bindingRowHeight = vpx(35);
      const std::size_t bindingStart = std::min(
          static_cast<std::size_t>(std::max(0, tabScroll)),
          hh::frontend::EditableKeyBindings.size());

      for (std::size_t index = bindingStart;
           index < hh::frontend::EditableKeyBindings.size(); ++index) {
        const std::size_t localIndex = index - bindingStart;
        const int row = static_cast<int>(localIndex / 2);
        const int column = static_cast<int>(localIndex % 2);
        const int buttonY = y + row * bindingRowHeight;
        if (buttonY + bindingHeight >= bottom)
          break;

        const auto &descriptor = hh::frontend::EditableKeyBindings[index];
        const bool capturing =
            pendingBinding && *pendingBinding == descriptor.action;
        std::wstring bindingLabel =
            wide(std::string(descriptor.label)) + L" · " +
            keyName(uiSettings.keyboardBinding(descriptor.action));
        if (capturing)
          bindingLabel = L"PRESS · " + bindingLabel;

        button(left + column * (bindingWidth + bindingGap), buttonY,
               bindingWidth, bindingHeight, std::move(bindingLabel),
               [this, action = descriptor.action] {
                 const auto pending = keyBindingEditor.pendingAction();
                 if (pending && *pending == action) {
                   keyBindingEditor.cancel();
                   notice = L"Keyboard rebinding cancelled.";
                   return;
                 }
                 keyBindingEditor.begin(action);
                 notice = L"Press a key for the selected action.";
               },
               capturing);
      }
    }
  } else {
    heading(L"Your first hotel");
    paragraph(L"Six rooms, three staff and a front desk. Keep guests happy, keep rooms clean, and grow.", 58);
    const std::array<const wchar_t *, 5> steps{
        L"1   Press play and watch your first guests check in.",
        L"2   Click a room or a person to see how they are doing.",
        L"3   Tasks shows what your staff are working on, and what is stuck.",
        L"4   Make your own rooms in Build: Room walls, then Furniture. R turns items.",
        L"5   When Alerts reports a complaint, open that guest and make it right."};
    for (const auto *step : steps) { if (y + vpx(52) >= bottom - vpx(70)) break; paragraph(step, 44); }
    if (y + vpx(38) < bottom) fullButton(L"Open the hotel", [this] {
      const auto result = ui.dispatchUiCommand(UiCommand{UiCommandType::SetSimulationSpeed, 0, 1});
      if (!result.message.empty()) notice = wide(result.message); page = Page::Rooms;
    });
    if (y + vpx(38) < bottom)
      fullButton(L"Start over", [this] { newCampaign(); }, false,
                 ButtonTone::Warning);
  }

  if (page != Page::Build && page != Page::Guide && !everythingShown) {
    const std::size_t count = pageRows(*this);
    if (count > 0) {
      const int scrollStep = pageScrollStep(*this);
      button(left, height - FooterHeight - vpx(42), halfControlWidth,
             std::max(px(20), vpx(28)), L"Back",
             [this, scrollStep] {
               tabScroll = std::max(0, tabScroll - scrollStep);
             });
      button(left + halfControlWidth + controlGap,
             height - FooterHeight - vpx(42), halfControlWidth,
             std::max(px(20), vpx(28)), L"More",
             [this, count, scrollStep] {
               const int maximum = static_cast<int>(count - 1);
               tabScroll =
                   std::min(maximum, tabScroll + scrollStep);
             });
    }
  }

  const std::size_t scrollCount = pageRows(*this);
  if (scrollCount > 6 && !everythingShown) {
    const int railX = width - px(8);
    const int railTop = panelLayout.contentTopPixels;
    const int railBottom = panelLayout.contentBottomPixels;
    const int railHeight = std::max(1, railBottom - railTop);
    const int thumbHeight = std::min(railHeight, std::max(vpx(24), railHeight / 6));
    const int maximumScroll = static_cast<int>(scrollCount - 1);
    const int clampedScroll = std::clamp(tabScroll, 0, maximumScroll);
    const int thumbTravel = std::max(0, railHeight - thumbHeight);
    const int thumbY =
        railTop + (maximumScroll == 0
                       ? 0
                       : thumbTravel * clampedScroll / maximumScroll);
    fill(dc, {railX, railTop, railX + std::max(1, px(1)), railBottom}, Line);
    fill(dc, {railX - px(1), thumbY, railX + px(2), thumbY + thumbHeight},
         Accent);
  }

  const int footerY = height - FooterHeight + px(9);
  const int footerControlHeight = std::max(px(22), vpx(31));
  const int footerGap = px(5);
  int footerX = px(15);
  const int speedWidth = px(56);
  for (std::size_t index = 0; index < Final07SpeedButtons.size(); ++index) {
    const int value = Final07SpeedButtons[index];
    button(footerX, footerY, speedWidth, footerControlHeight,
           value == 0 ? std::wstring{} : std::to_wstring(value) + L"×",
           [this, value] {
             const auto result = ui.dispatchUiCommand(
                 UiCommand{UiCommandType::SetSimulationSpeed, 0, value});
             if (!result.message.empty())
               notice = wide(result.message);
             refreshUi();
           },
           speed == value, ButtonTone::Normal,
           value == 0 ? std::optional(Icon::Pause)
           : value == 1 ? std::optional(Icon::Play)
                        : std::nullopt);
    if (value == 0)
      buttons.back().label = L"Pause";
    footerX += speedWidth + footerGap;
  }

  footerX += px(19);
  const int floorButtonWidth = px(35);
  const int floorLabelWidth = px(65);
  button(footerX, footerY, floorButtonWidth, footerControlHeight, L"−",
         [this] { changeFloor(floor - 1); });
  footerX += floorButtonWidth + px(7);
  drawText(dc, small, L"Floor " + std::to_wstring(hud.activeFloor), footerX,
           footerY + vpx(7), floorLabelWidth, std::max(px(16), vpx(24)), ChromeText,
           DT_CENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
  footerX += floorLabelWidth + px(7);
  button(footerX, footerY, floorButtonWidth, footerControlHeight, L"+",
         [this] { changeFloor(floor + 1); });
  footerX += floorButtonWidth + px(17);

  const int wallsWidth = px(102);
  button(footerX, footerY, wallsWidth, footerControlHeight, L"Walls", [this] {
    wallMode = static_cast<hh::renderer::WallRenderMode>(
        (static_cast<int>(wallMode) + 1) % 3);
    refreshUi();
  }, false, ButtonTone::Normal, Icon::Wall);
  footerX += wallsWidth + px(8);

  const int overlayWidth = px(103);
  button(footerX, footerY, overlayWidth, footerControlHeight, L"Views [O]",
         openPage(Page::Overlays), false, ButtonTone::Normal, Icon::Views);
  footerX += overlayWidth + px(14);

  drawText(dc, small,
           overlayName(managementOverlay) + L" · " + wide(hud.currentTool) +
               (wallMode == hh::renderer::WallRenderMode::Cutaway      ? L" · low walls"
              : wallMode == hh::renderer::WallRenderMode::Blueprint ? L" · outline walls"
                                                                    : L" · full walls"),
           footerX, footerY + vpx(7),
           std::max(1, width - footerX - px(20)), std::max(px(15), vpx(22)), ChromeMuted,
           DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

  drawText(dc, small, notice, px(22), HeaderHeight - px(20),
           std::max(1, sidebarX - px(44)), px(18), ChromeMuted,
           DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS);

  controlTreeEpoch.markRendered();
  focusedButton =
      final07ValidatedControlIndex(focusedButton, buttons.size());
  hoveredButton =
      final07ValidatedControlIndex(hoveredButton, buttons.size());
  if (hoveredButton < 0)
    SetCursor(LoadCursorW(nullptr, IDC_ARROW));

  BitBlt(output, 0, 0, width, HeaderHeight, dc, 0, 0, SRCCOPY);
  BitBlt(output, sidebarX, HeaderHeight, SidebarWidth, height - HeaderHeight - FooterHeight,
         dc, sidebarX, HeaderHeight, SRCCOPY);
  BitBlt(output, 0, height - FooterHeight, width, FooterHeight, dc, 0,
         height - FooterHeight, SRCCOPY);
  SelectObject(dc, previous);
  DeleteObject(bitmap);
  DeleteDC(dc);
}
} // namespace hh::client
