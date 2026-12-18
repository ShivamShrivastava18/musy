#include "arrows.h"

#include <math.h>

namespace {

struct P { float x, y; };

// Shapes on a 24 x 24 grid, y down. The last point is the arrow tip.
const P STRAIGHT[] = {{12, 22}, {12, 3}};
const P RIGHT[] = {{8, 22}, {8, 14}, {8.6f, 11.5f}, {10.5f, 9.6f}, {13, 9}, {21, 9}};
const P SLIGHT_RIGHT[] = {{9, 22}, {9, 15}, {9.6f, 12.6f}, {18, 4}};
const P SHARP_RIGHT[] = {{8, 22}, {8, 6}, {18, 18}};
const P UTURN_RIGHT[] = {{6, 22}, {6, 10}, {6.8f, 7}, {9, 4.8f}, {12, 4}, {15, 4.8f},
                         {17.2f, 7}, {18, 10}, {18, 19}};

struct Pen {
  U8G2& d;
  int x, y, size;
  bool mirror;
  int px(float gx) const { return x + (int)lroundf((mirror ? 24 - gx : gx) * size / 24.0f); }
  int py(float gy) const { return y + (int)lroundf(gy * size / 24.0f); }
  int thick() const { return size >= 28 ? 4 : (size >= 16 ? 3 : 2); }

  void line(float x0, float y0, float x1, float y1) {
    int t = thick();
    int lo = -(t / 2), hi = lo + t - 1;
    for (int dx = lo; dx <= hi; dx++)
      for (int dy = lo; dy <= hi; dy++)
        d.drawLine(px(x0) + dx, py(y0) + dy, px(x1) + dx, py(y1) + dy);
  }

  void head(P from, P tip) {
    float vx = tip.x - from.x, vy = tip.y - from.y;
    float len = sqrtf(vx * vx + vy * vy);
    if (len <= 0) return;
    vx /= len; vy /= len;
    const float L = 7.0f, W = 6.0f;  // grid units
    float bx = tip.x - vx * L, by = tip.y - vy * L;
    float nx = -vy, ny = vx;
    d.drawTriangle(px(tip.x + vx), py(tip.y + vy), px(bx + nx * W), py(by + ny * W),
                   px(bx - nx * W), py(by - ny * W));
  }

  void path(const P* p, int n) {
    // Stop the shaft inside the head so the tip stays sharp.
    P a = p[n - 2], tip = p[n - 1];
    float vx = tip.x - a.x, vy = tip.y - a.y;
    float len = sqrtf(vx * vx + vy * vy);
    P end = {tip.x - vx / len * 5.0f, tip.y - vy / len * 5.0f};
    for (int i = 0; i < n - 2; i++) line(p[i].x, p[i].y, p[i + 1].x, p[i + 1].y);
    line(a.x, a.y, end.x, end.y);
    head(a, tip);
  }

  void ring(float cx, float cy, float r) {
    int R = (int)lroundf(r * size / 24.0f);
    for (int i = 0; i < thick(); i++) d.drawCircle(px(cx), py(cy), R - i);
  }
};

}  // namespace

#define DRAW(shape) pen.path(shape, sizeof(shape) / sizeof(shape[0]))

void drawManeuver(U8G2& d, Maneuver m, uint8_t exitNo, int x, int y, int size, uint8_t color) {
  d.setDrawColor(color);
  bool mirror = m == Maneuver::Left || m == Maneuver::SlightLeft || m == Maneuver::SharpLeft ||
                m == Maneuver::UTurnLeft;
  Pen pen{d, x, y, size, mirror};
  switch (m) {
    case Maneuver::Left:
    case Maneuver::Right:
      DRAW(RIGHT);
      break;
    case Maneuver::SlightLeft:
    case Maneuver::SlightRight:
      DRAW(SLIGHT_RIGHT);
      break;
    case Maneuver::SharpLeft:
    case Maneuver::SharpRight:
      DRAW(SHARP_RIGHT);
      break;
    case Maneuver::UTurnLeft:
    case Maneuver::UTurnRight:
      DRAW(UTURN_RIGHT);
      break;
    case Maneuver::Roundabout: {
      // India drives on the left, so roundabouts turn clockwise.
      pen.ring(12, 11, 6);
      pen.line(12, 23, 12, 17);
      const P out[] = {{16.5f, 6.5f}, {21, 2}};
      pen.path(out, 2);
      if (exitNo > 0 && size >= 28) {
        char s[4];
        s[0] = (char)('0' + (exitNo % 10));
        s[1] = 0;
        d.setFont(u8g2_font_helvB08_tf);
        d.setFontMode(1);
        d.drawStr(pen.px(12) - d.getStrWidth(s) / 2 + 1, pen.py(11) + 4, s);
      }
      break;
    }
    case Maneuver::Arrive: {
      // Map pin
      int cx = pen.px(12), cy = pen.py(9), r = size * 7 / 24;
      d.drawDisc(cx, cy, r);
      d.drawTriangle(cx - r + 1, cy + r / 2, cx + r, cy + r / 2, cx, pen.py(23));
      d.setDrawColor(color ^ 1);
      d.drawDisc(cx, cy, r / 2 > 1 ? r / 2 - 1 : 1);
      d.setDrawColor(color);
      break;
    }
    case Maneuver::Straight:
    default:
      DRAW(STRAIGHT);
      break;
  }
}
