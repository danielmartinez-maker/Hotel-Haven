#pragma once
#include <windows.h>

// Smooth shapes and line icons for the management UI, drawn over GDI.
namespace hh::client::draw {

enum class Icon {
  Build, Room, Staff, Guests, Supplies, Operations,
  Finance, Alerts, Goals, Views, Settings, Guide,
  Star, Smile, Frown, Clock, Save, Load, Pause, Play,
  Wall, Door, Remove, Bath, Lamp, Plant, Chair, Stairs, Tick
};

// Keeps the drawing library loaded for as long as it lives.
class Session {
public:
  Session();
  ~Session();
  Session(const Session &) = delete;
  Session &operator=(const Session &) = delete;

private:
  ULONG_PTR token_{};
};

void roundFill(HDC dc, const RECT &rect, int radius, COLORREF color);
void roundFrame(HDC dc, const RECT &rect, int radius, COLORREF color,
                float thickness = 1.f);
void circle(HDC dc, int centerX, int centerY, int radius, COLORREF color);
// Filled part of a rounded track; permille is clamped to 0–1000.
void meter(HDC dc, const RECT &rect, int permille, COLORREF track,
           COLORREF color);
void icon(HDC dc, Icon which, const RECT &rect, COLORREF color);

} // namespace hh::client::draw
