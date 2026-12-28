#include "UiDraw.h"
#include <algorithm>
#include <initializer_list>
#include <utility>

// GDI+ expects these names, which NOMINMAX removes.
namespace Gdiplus {
using std::max;
using std::min;
} // namespace Gdiplus
#include <objidl.h>
#include <gdiplus.h>

namespace hh::client::draw {
namespace {
using Gdiplus::Graphics;
using Gdiplus::GraphicsPath;
using Gdiplus::PointF;
using Gdiplus::REAL;

Gdiplus::Color opaque(COLORREF color) {
  return {255, GetRValue(color), GetGValue(color), GetBValue(color)};
}

void smooth(Graphics &graphics) {
  graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
}

void roundedPath(GraphicsPath &path, REAL x, REAL y, REAL w, REAL h, REAL r) {
  const REAL d = std::max<REAL>(1.f, std::min({r * 2, w, h}));
  path.AddArc(x, y, d, d, 180, 90);
  path.AddArc(x + w - d, y, d, d, 270, 90);
  path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
  path.AddArc(x, y + h - d, d, d, 90, 90);
  path.CloseFigure();
}

// Icons are drawn on a 24 by 24 grid scaled into their rectangle.
class Pencil {
public:
  Pencil(HDC dc, const RECT &rect, COLORREF color)
      : graphics_(dc), brush_(opaque(color)), pen_(opaque(color), 2.f) {
    smooth(graphics_);
    const REAL w = static_cast<REAL>(rect.right - rect.left),
               h = static_cast<REAL>(rect.bottom - rect.top),
               scale = std::min(w, h) / 24.f;
    graphics_.TranslateTransform(
        static_cast<REAL>(rect.left) + (w - 24 * scale) * .5f,
        static_cast<REAL>(rect.top) + (h - 24 * scale) * .5f);
    graphics_.ScaleTransform(scale, scale);
    pen_.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound,
                    Gdiplus::DashCapRound);
    pen_.SetLineJoin(Gdiplus::LineJoinRound);
  }
  void lines(std::initializer_list<PointF> points, bool closed = false) {
    if (closed)
      graphics_.DrawPolygon(&pen_, points.begin(), static_cast<INT>(points.size()));
    else
      graphics_.DrawLines(&pen_, points.begin(), static_cast<INT>(points.size()));
  }
  void solid(std::initializer_list<PointF> points) {
    graphics_.FillPolygon(&brush_, points.begin(), static_cast<INT>(points.size()));
    graphics_.DrawPolygon(&pen_, points.begin(), static_cast<INT>(points.size()));
  }
  void rect(REAL x, REAL y, REAL w, REAL h, REAL r = 1.5f, bool filled = false) {
    GraphicsPath path;
    roundedPath(path, x, y, w, h, r);
    if (filled)
      graphics_.FillPath(&brush_, &path);
    else
      graphics_.DrawPath(&pen_, &path);
  }
  void ring(REAL x, REAL y, REAL r) {
    graphics_.DrawEllipse(&pen_, x - r, y - r, r * 2, r * 2);
  }
  void dot(REAL x, REAL y, REAL r) {
    graphics_.FillEllipse(&brush_, x - r, y - r, r * 2, r * 2);
  }
  void arc(REAL x, REAL y, REAL w, REAL h, REAL from, REAL sweep) {
    graphics_.DrawArc(&pen_, x, y, w, h, from, sweep);
  }

private:
  Graphics graphics_;
  Gdiplus::SolidBrush brush_;
  Gdiplus::Pen pen_;
};
} // namespace

Session::Session() {
  Gdiplus::GdiplusStartupInput input;
  if (Gdiplus::GdiplusStartup(&token_, &input, nullptr) != Gdiplus::Ok)
    token_ = 0;
}
Session::~Session() {
  if (token_)
    Gdiplus::GdiplusShutdown(token_);
}

void roundFill(HDC dc, const RECT &rect, int radius, COLORREF color) {
  if (rect.right <= rect.left || rect.bottom <= rect.top)
    return;
  Graphics graphics(dc);
  smooth(graphics);
  GraphicsPath path;
  roundedPath(path, static_cast<REAL>(rect.left), static_cast<REAL>(rect.top),
              static_cast<REAL>(rect.right - rect.left),
              static_cast<REAL>(rect.bottom - rect.top),
              static_cast<REAL>(radius));
  const Gdiplus::SolidBrush brush(opaque(color));
  graphics.FillPath(&brush, &path);
}

void roundFrame(HDC dc, const RECT &rect, int radius, COLORREF color,
                float thickness) {
  if (rect.right <= rect.left || rect.bottom <= rect.top)
    return;
  Graphics graphics(dc);
  smooth(graphics);
  GraphicsPath path;
  const REAL inset = thickness * .5f;
  roundedPath(path, static_cast<REAL>(rect.left) + inset,
              static_cast<REAL>(rect.top) + inset,
              static_cast<REAL>(rect.right - rect.left) - thickness,
              static_cast<REAL>(rect.bottom - rect.top) - thickness,
              static_cast<REAL>(radius) - inset);
  const Gdiplus::Pen pen(opaque(color), thickness);
  graphics.DrawPath(&pen, &path);
}

void circle(HDC dc, int centerX, int centerY, int radius, COLORREF color) {
  roundFill(dc, {centerX - radius, centerY - radius, centerX + radius,
                 centerY + radius}, radius, color);
}

void meter(HDC dc, const RECT &rect, int permille, COLORREF track,
           COLORREF color) {
  const int radius = (rect.bottom - rect.top) / 2;
  roundFill(dc, rect, radius, track);
  const int amount = std::clamp(permille, 0, 1000);
  if (amount == 0)
    return;
  RECT part = rect;
  part.right = part.left +
               std::max(rect.bottom - rect.top,
                        (rect.right - rect.left) * static_cast<LONG>(amount) / 1000);
  roundFill(dc, part, radius, color);
}

void icon(HDC dc, Icon which, const RECT &rect, COLORREF color) {
  Pencil p(dc, rect, color);
  switch (which) {
  case Icon::Build:
    p.solid({{5, 5}, {15, 5}, {18, 8}, {15, 9.5f}, {5, 9.5f}});
    p.rect(9, 10, 3.4f, 11, 1.4f, true);
    break;
  case Icon::Room:
    p.lines({{3, 5}, {3, 19}});
    p.lines({{3, 16}, {21, 16}, {21, 19}});
    p.lines({{21, 16}, {21, 12}, {18, 10}, {10, 10}, {10, 15}});
    p.dot(6.6f, 12, 2.1f);
    break;
  case Icon::Staff:
    p.dot(12, 7, 3.8f);
    p.arc(4.5f, 13, 15, 14, 180, 180);
    p.lines({{4.5f, 20}, {19.5f, 20}});
    p.solid({{12, 14}, {13.2f, 17.5f}, {12, 19}, {10.8f, 17.5f}});
    break;
  case Icon::Guests:
    p.dot(8.5f, 8, 3.3f);
    p.arc(2.5f, 13.5f, 12, 12, 180, 180);
    p.dot(17, 9.5f, 2.6f);
    p.arc(13.5f, 14.5f, 8, 10, 235, 125);
    p.lines({{2.5f, 19.5f}, {21.5f, 19.5f}});
    break;
  case Icon::Supplies:
    p.lines({{12, 3}, {20.5f, 7.5f}, {20.5f, 16.5f}, {12, 21}, {3.5f, 16.5f},
             {3.5f, 7.5f}}, true);
    p.lines({{3.5f, 7.5f}, {12, 12}, {20.5f, 7.5f}});
    p.lines({{12, 12}, {12, 21}});
    break;
  case Icon::Operations:
    p.rect(5, 4.5f, 14, 16.5f, 2.5f);
    p.rect(8.5f, 2.5f, 7, 4, 1.5f, true);
    p.lines({{8.5f, 12}, {10.5f, 14}, {15.5f, 9.5f}});
    p.lines({{8.5f, 17.5f}, {15.5f, 17.5f}});
    break;
  case Icon::Finance:
    p.ring(12, 12, 9);
    p.lines({{12, 6}, {12, 18}});
    p.lines({{15.3f, 8.7f}, {10.3f, 8.5f}, {8.9f, 10.3f}, {10.3f, 12},
             {13.7f, 12}, {15.1f, 13.7f}, {13.7f, 15.5f}, {8.7f, 15.3f}});
    break;
  case Icon::Alerts:
    p.arc(6, 4, 12, 13, 180, 180);
    p.lines({{6, 10.5f}, {6, 14.5f}, {4, 17.5f}, {20, 17.5f}, {18, 14.5f},
             {18, 10.5f}});
    p.dot(12, 20.6f, 1.8f);
    p.lines({{12, 2.6f}, {12, 4}});
    break;
  case Icon::Goals:
    p.lines({{5.5f, 3}, {5.5f, 21}});
    p.solid({{6, 4.5f}, {18.5f, 4.5f}, {15.5f, 8.7f}, {18.5f, 13}, {6, 13}});
    break;
  case Icon::Views:
    p.lines({{12, 3.5f}, {21, 8.5f}, {12, 13.5f}, {3, 8.5f}}, true);
    p.lines({{3, 12.5f}, {12, 17.3f}, {21, 12.5f}});
    p.lines({{3, 16.3f}, {12, 21}, {21, 16.3f}});
    break;
  case Icon::Settings:
    for (const auto &[y, x] : {std::pair{6.f, 15.f}, {12.f, 8.f}, {18.f, 14.f}}) {
      p.lines({{3.5f, y}, {20.5f, y}});
      p.dot(x, y, 2.9f);
    }
    break;
  case Icon::Guide:
    p.lines({{12, 6.5f}, {8, 4.5f}, {3, 4.5f}, {3, 18.5f}, {8, 18.5f},
             {12, 20.5f}, {16, 18.5f}, {21, 18.5f}, {21, 4.5f}, {16, 4.5f}},
            true);
    p.lines({{12, 6.5f}, {12, 20}});
    break;
  case Icon::Star:
    p.solid({{12, 3}, {14.7f, 8.8f}, {21, 9.5f}, {16.3f, 13.8f}, {17.6f, 20},
             {12, 16.9f}, {6.4f, 20}, {7.7f, 13.8f}, {3, 9.5f}, {9.3f, 8.8f}});
    break;
  case Icon::Smile:
  case Icon::Frown:
    p.ring(12, 12, 9);
    p.dot(8.8f, 9.8f, 1.4f);
    p.dot(15.2f, 9.8f, 1.4f);
    if (which == Icon::Smile)
      p.arc(7.5f, 8.5f, 9, 8.5f, 20, 140);
    else
      p.arc(7.8f, 14, 8.4f, 7, 200, 140);
    break;
  case Icon::Clock:
    p.ring(12, 12, 9);
    p.lines({{12, 6.8f}, {12, 12}, {15.8f, 14.2f}});
    break;
  case Icon::Save:
    p.lines({{4, 4}, {17, 4}, {20, 7}, {20, 20}, {4, 20}}, true);
    p.rect(8, 4, 7, 5, .8f, true);
    p.rect(7.5f, 13, 9, 7, .8f);
    break;
  case Icon::Load:
    p.lines({{3, 19}, {3, 5}, {9, 5}, {11, 8}, {19, 8}, {19, 11}});
    p.lines({{3, 19}, {6.5f, 11}, {22, 11}, {18.5f, 19}}, true);
    break;
  case Icon::Pause:
    p.rect(6.5f, 5, 4, 14, 1.2f, true);
    p.rect(13.5f, 5, 4, 14, 1.2f, true);
    break;
  case Icon::Play:
    p.solid({{8, 6}, {17.5f, 12}, {8, 18}});
    break;
  case Icon::Wall:
    p.rect(3, 5, 18, 14, 1.f);
    p.lines({{3, 9.7f}, {21, 9.7f}});
    p.lines({{3, 14.4f}, {21, 14.4f}});
    p.lines({{12, 5}, {12, 9.7f}});
    p.lines({{7.5f, 9.7f}, {7.5f, 14.4f}});
    p.lines({{16.5f, 9.7f}, {16.5f, 14.4f}});
    p.lines({{12, 14.4f}, {12, 19}});
    break;
  case Icon::Door:
    p.rect(6, 3, 12, 18, 1.f);
    p.dot(14.8f, 12.4f, 1.4f);
    p.lines({{3, 21}, {21, 21}});
    break;
  case Icon::Remove:
    p.lines({{4, 7}, {20, 7}});
    p.lines({{9, 7}, {9.6f, 4}, {14.4f, 4}, {15, 7}});
    p.lines({{6, 7}, {7, 20.5f}, {17, 20.5f}, {18, 7}});
    p.lines({{10.4f, 11}, {10.6f, 16.8f}});
    p.lines({{13.6f, 11}, {13.4f, 16.8f}});
    break;
  case Icon::Bath:
    p.lines({{2.5f, 12.5f}, {21.5f, 12.5f}, {19.5f, 18}, {4.5f, 18}}, true);
    p.lines({{5, 12}, {5, 6}, {7.5f, 4}, {10, 6}});
    p.lines({{7, 18.5f}, {6.5f, 21}});
    p.lines({{17, 18.5f}, {17.5f, 21}});
    break;
  case Icon::Lamp:
    p.solid({{8.5f, 4}, {15.5f, 4}, {19, 12}, {5, 12}});
    p.lines({{12, 12}, {12, 20}});
    p.lines({{8, 20.5f}, {16, 20.5f}});
    break;
  case Icon::Plant:
    p.solid({{7.5f, 15}, {16.5f, 15}, {15.3f, 21}, {8.7f, 21}});
    p.lines({{12, 14}, {12, 8}});
    p.dot(12, 5.5f, 3);
    p.dot(7.7f, 9, 2.8f);
    p.dot(16.3f, 9, 2.8f);
    break;
  case Icon::Chair:
    p.lines({{7, 3}, {7, 21}});
    p.lines({{7, 13}, {17, 13}, {17, 21}});
    p.rect(6, 3, 3, 10, 1.f, true);
    break;
  case Icon::Stairs:
    p.lines({{3, 20}, {8, 20}, {8, 15}, {13, 15}, {13, 10}, {18, 10}, {18, 5},
             {21.5f, 5}});
    break;
  case Icon::Tick:
    p.lines({{4.5f, 12.5f}, {10, 18}, {20, 6.5f}});
    break;
  }
}
} // namespace hh::client::draw
