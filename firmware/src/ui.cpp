#include "ui.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "arrows.h"
#include "config.h"

#define F_SMALL u8g2_font_6x10_tf
#define F_TITLE u8g2_font_helvB14_tf
#define F_BANNER u8g2_font_helvB12_tf
#define F_SUB u8g2_font_helvR10_tf
#define F_MED u8g2_font_helvB10_tf
#define F_BIG u8g2_font_logisoso32_tn
#define F_DIST u8g2_font_logisoso20_tf
#define F_BOOT u8g2_font_logisoso28_tf

namespace {

const int W = 128;
const int H = 64;
const int PAD = 4;

const char* const DAYS[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
const char* const MONTHS[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                              "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

struct Ctx {
  U8G2& d;
  const App& app;
  uint32_t now;
  bool moving = false;
};

void fmtDuration(char* out, size_t n, uint32_t ms) {
  uint32_t s = ms / 1000;
  if (s >= 3600) snprintf(out, n, "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
  else snprintf(out, n, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
}

void fmtDist(char* out, size_t n, uint32_t m) {
  if (m < 1000) {
    // Round like Maps does: 10 m steps under a kilometre, 50 m past 300 m.
    uint32_t step = m >= 300 ? 50 : 10;
    snprintf(out, n, "%u m", (unsigned)((m + step / 2) / step * step));
  } else if (m < 10000) {
    snprintf(out, n, "%u.%u km", (unsigned)(m / 1000), (unsigned)(m % 1000 / 100));
  } else {
    snprintf(out, n, "%u km", (unsigned)((m + 500) / 1000));
  }
}

bool fmtClock(const App& app, uint32_t now, char* out, size_t n) {
  int h, mi;
  if (!app.model.clock.local(now, &h, &mi, nullptr, nullptr, nullptr)) {
    snprintf(out, n, "--:--");
    return false;
  }
  snprintf(out, n, "%02d:%02d", h, mi);
  return true;
}

void textCentered(U8G2& d, int baseline, const char* s) {
  d.drawUTF8((W - d.getUTF8Width(s)) / 2, baseline, s);
}

void textRight(U8G2& d, int right, int baseline, const char* s) {
  d.drawUTF8(right - d.getUTF8Width(s), baseline, s);
}

// Text that scrolls sideways when it does not fit in w pixels.
void marquee(Ctx& c, int x, int baseline, int w, const char* s, uint32_t since) {
  U8G2& d = c.d;
  int tw = d.getUTF8Width(s);
  if (tw <= w) {
    d.drawUTF8(x, baseline, s);
    return;
  }
  const int gap = 24;
  const uint32_t pause = 1500;
  uint32_t t = c.now - since;
  int off = 0;
  if (t > pause) off = (int)(((t - pause) * 25 / 1000) % (uint32_t)(tw + gap));
  int top = baseline - d.getAscent() - 1;
  int bottom = baseline - d.getDescent() + 1;
  d.setClipWindow(x, top < 0 ? 0 : top, x + w, bottom > H ? H : bottom);
  d.drawUTF8(x - off, baseline, s);
  d.drawUTF8(x - off + tw + gap, baseline, s);
  d.setMaxClipWindow();
  c.moving = true;
}

void statusLine(Ctx& c, int baseline, const char* left) {
  U8G2& d = c.d;
  d.setFont(F_SMALL);
  char buf[16];
  if (left) {
    d.drawUTF8(PAD, baseline, left);
  } else if (c.app.model.battery >= 0) {
    snprintf(buf, sizeof(buf), "PHONE %d%%", c.app.model.battery);
    d.drawUTF8(PAD, baseline, buf);
  } else {
    d.drawUTF8(PAD, baseline, "PHONE");
  }
  if (fmtClock(c.app, c.now, buf, sizeof(buf))) textRight(d, W - PAD, baseline, buf);
}

void progressBar(Ctx& c, int y, int h) {
  const Media& m = c.app.model.media;
  U8G2& d = c.d;
  int w = W - 2 * PAD;
  d.drawFrame(PAD, y, w, h);
  if (m.durMs > 0) {
    uint32_t p = m.positionAt(c.now);
    int fill = (int)((uint64_t)(w - 4) * p / m.durMs);
    if (fill > 0) d.drawBox(PAD + 2, y + 2, fill, h - 4);
  }
}

void playIcon(U8G2& d, int x, int y, bool playing) {
  // 7 x 8 icon, top-left at (x, y)
  if (playing) {
    d.drawTriangle(x, y, x, y + 8, x + 7, y + 4);
  } else {
    d.drawBox(x, y, 2, 8);
    d.drawBox(x + 4, y, 2, 8);
  }
}

void turnBanner(Ctx& c) {
  U8G2& d = c.d;
  const Nav& n = c.app.model.nav;
  d.drawBox(0, 0, W, 18);
  drawManeuver(d, n.maneuver, n.exit, 2, 1, 16, 0);
  d.setDrawColor(0);
  d.setFontMode(1);
  char dist[16];
  fmtDist(dist, sizeof(dist), n.distM);
  d.setFont(F_BANNER);
  d.drawUTF8(22, 14, dist);
  int x = 22 + d.getUTF8Width(dist) + 5;
  d.setFont(F_SMALL);
  int room = W - 2 - x;
  if (room > 12) {
    d.setClipWindow(x, 0, W - 2, 18);
    d.drawUTF8(x, 13, n.road);
    d.setMaxClipWindow();
  }
  d.setDrawColor(1);
}

void screenBoot(Ctx& c) {
  U8G2& d = c.d;
  d.setFont(F_BOOT);
  textCentered(d, 36, "musy");
  d.setFont(F_SMALL);
  if (c.now - c.app.bootAt() < SPLASH_MS) {
    textCentered(d, 56, "v" MUSY_VERSION);
    c.moving = true;  // splash ends on its own
    return;
  }
  const char* msg = c.app.everConnected() ? "Phone lost" : "Looking for phone";
  int dots = (int)(c.now / 400 % 4);
  int w = d.getUTF8Width(msg);
  int x = (W - w - 3 * 6) / 2;
  d.drawUTF8(x, 56, msg);
  for (int i = 0; i < dots; i++) d.drawBox(x + w + 2 + i * 5, 54, 2, 2);
  c.moving = true;
}

void screenNowPlaying(Ctx& c, bool alert) {
  U8G2& d = c.d;
  const Media& m = c.app.model.media;
  if (alert) {
    turnBanner(c);
    d.setFont(F_TITLE);
    marquee(c, PAD, 37, W - 2 * PAD, m.title, m.titleSinceMs);
    d.setFont(F_SUB);
    marquee(c, PAD, 50, W - 2 * PAD, m.artist, m.titleSinceMs);
    progressBar(c, 56, 5);
    return;
  }
  statusLine(c, 8, nullptr);
  d.setFont(F_TITLE);
  marquee(c, PAD, 28, W - 2 * PAD, m.title, m.titleSinceMs);
  d.setFont(F_SUB);
  marquee(c, PAD, 42, W - 2 * PAD, m.artist, m.titleSinceMs);
  progressBar(c, 46, 5);
  char a[12], b[12];
  fmtDuration(a, sizeof(a), m.positionAt(c.now));
  fmtDuration(b, sizeof(b), m.durMs);
  d.setFont(F_SMALL);
  d.drawUTF8(PAD, 62, a);
  if (m.durMs) textRight(d, W - PAD, 62, b);
  playIcon(d, W / 2 - 3, 54, m.playing);
  if (m.playing) c.moving = true;  // the clock and bar tick
}

void screenIdle(Ctx& c, bool alert) {
  U8G2& d = c.d;
  if (alert) turnBanner(c);
  else statusLine(c, 8, nullptr);
  d.setFont(F_MED);
  textCentered(d, 37, "Nothing playing");
  d.setFont(F_SMALL);
  textCentered(d, 53, "Press play");
}

void screenClock(Ctx& c, bool alert) {
  U8G2& d = c.d;
  char t[8];
  fmtClock(c.app, c.now, t, sizeof(t));
  if (alert) {
    turnBanner(c);
    d.setFont(F_BIG);
    textCentered(d, 58, t);
    return;
  }
  d.setFont(F_BIG);
  textCentered(d, 38, t);
  int wd = 0, md = 1, mo = 0;
  if (c.app.model.clock.local(c.now, nullptr, nullptr, &wd, &md, &mo)) {
    char date[20];
    snprintf(date, sizeof(date), "%s %d %s", DAYS[wd % 7], md, MONTHS[mo % 12]);
    d.setFont(F_SUB);
    textCentered(d, 51, date);
  }
  if (c.app.model.battery >= 0) {
    char b[16];
    snprintf(b, sizeof(b), "PHONE %d%%", c.app.model.battery);
    d.setFont(F_SMALL);
    textCentered(d, 62, b);
  }
}

void screenVolume(Ctx& c) {
  U8G2& d = c.d;
  int v = c.app.volumeShown();
  d.setFont(F_SMALL);
  d.drawUTF8(PAD + 1, 9, "VOLUME");
  char s[8];
  snprintf(s, sizeof(s), "%d", v);
  d.setFont(F_BIG);
  textCentered(d, 45, s);
  const int n = 10, gap = 2, x0 = PAD + 1;
  int segW = (W - 2 * x0 - gap * (n - 1)) / n;
  int lit = (v + 5) / 10;
  for (int i = 0; i < n; i++) {
    int x = x0 + i * (segW + gap);
    if (i < lit) d.drawBox(x, 52, segW, 9);
    else d.drawFrame(x, 52, segW, 9);
  }
}

void screenDirections(Ctx& c) {
  U8G2& d = c.d;
  const Nav& n = c.app.model.nav;
  drawManeuver(d, n.maneuver, n.exit, 2, 2, 40);
  char s[16];
  fmtDist(s, sizeof(s), n.distM);
  // Number large, unit small, so "1.2 km" still fits beside the arrow.
  char* unit = strchr(s, ' ');
  if (unit) *unit++ = 0;
  d.setFont(F_DIST);
  d.drawUTF8(48, 24, s);
  if (unit) {
    int x = 48 + d.getUTF8Width(s) + 3;
    d.setFont(F_MED);
    d.drawUTF8(x, 24, unit);
  }
  d.setFont(F_SUB);
  marquee(c, 48, 39, W - 48 - 2, n.road, n.roadSinceMs);
  d.drawHLine(PAD, 46, W - 2 * PAD);
  d.setFont(F_SMALL);
  snprintf(s, sizeof(s), "%u min", (unsigned)n.remainMin);
  d.drawUTF8(PAD, 59, s);
  fmtDist(s, sizeof(s), n.remainM);
  textCentered(d, 59, s);
  if (n.eta[0]) textRight(d, W - PAD, 59, n.eta);
}

void screenNoRoute(Ctx& c) {
  U8G2& d = c.d;
  statusLine(c, 8, "DIRECTIONS");
  d.setFont(F_TITLE);
  textCentered(d, 34, "No route");
  d.setFont(F_SMALL);
  textCentered(d, 48, "Start Maps on phone");
  textCentered(d, 61, "MODE: back to music");
}

void screenMessage(Ctx& c) {
  U8G2& d = c.d;
  const Notice& n = c.app.model.notice;
  char app[sizeof(n.app)];
  size_t i = 0;
  for (; n.app[i] && i < sizeof(app) - 1; i++) app[i] = (char)toupper((unsigned char)n.app[i]);
  app[i] = 0;
  statusLine(c, 8, app[0] ? app : "MESSAGE");
  d.setFont(F_TITLE);
  marquee(c, PAD, 28, W - 2 * PAD, n.sender, n.stampMs);
  d.setFont(F_SUB);
  marquee(c, PAD, 42, W - 2 * PAD, n.text, n.stampMs);
  d.drawHLine(PAD, 47, W - 2 * PAD);
  char f[24];
  unsigned u = c.app.unread();
  snprintf(f, sizeof(f), "%u new message%s", u, u == 1 ? "" : "s");
  d.setFont(F_SMALL);
  d.drawUTF8(PAD, 60, f);
}

void screenAsk(Ctx& c) {
  U8G2& d = c.d;
  const Ask& k = c.app.model.ask;
  d.setFont(F_SMALL);
  d.drawUTF8(PAD, 8, "ASK");
  const char* head = k.state == AskState::Listening ? "Listening"
                     : k.state == AskState::Thinking ? "Thinking"
                                                     : "Done";
  d.setFont(F_TITLE);
  d.drawUTF8(PAD, 28, head);

  if (k.state == AskState::Listening) {
    // Moving level bars
    const int n = 16, gap = 3;
    int bw = (W - 2 * PAD - gap * (n - 1)) / n;
    for (int i = 0; i < n; i++) {
      float t = c.now / 1000.0f;
      float v = 0.5f + 0.5f * sinf(t * 7.0f + i * 1.7f) * cosf(t * 3.1f + i * 0.6f);
      int h = 3 + (int)(v * 13);
      d.drawBox(PAD + i * (bw + gap), 48 - h, bw, h);
    }
    c.moving = true;
  } else if (k.state == AskState::Thinking) {
    int step = (int)(c.now / 250 % 3);
    for (int i = 0; i < 3; i++) {
      if (i == step) d.drawDisc(52 + i * 12, 40, 3);
      else d.drawCircle(52 + i * 12, 40, 3);
    }
    c.moving = true;
  }

  d.setFont(F_SMALL);
  const char* foot = k.text[0] ? k.text
                     : k.state == AskState::Listening ? "Say a song or place"
                                                      : "";
  if (k.state == AskState::Answer) {
    d.setFont(F_SUB);
    marquee(c, PAD, 46, W - 2 * PAD, foot, k.stampMs);
  } else {
    marquee(c, PAD, 61, W - 2 * PAD, foot, k.stampMs);
  }
}

}  // namespace

bool drawUi(U8G2& d, const App& app, uint32_t now) {
  Ctx c{d, app, now};
  d.clearBuffer();
  d.setDrawColor(1);
  d.setFontMode(1);
  d.setFontPosBaseline();
  d.setMaxClipWindow();

  bool alert = app.turnAlert(now);
  switch (app.screen(now)) {
    case Screen::Boot: screenBoot(c); break;
    case Screen::NowPlaying: screenNowPlaying(c, alert); break;
    case Screen::Idle: screenIdle(c, alert); break;
    case Screen::Clock: screenClock(c, alert); break;
    case Screen::Volume: screenVolume(c); break;
    case Screen::Directions: screenDirections(c); break;
    case Screen::NoRoute: screenNoRoute(c); break;
    case Screen::Message: screenMessage(c); break;
    case Screen::Ask: screenAsk(c); break;
  }
  return c.moving;
}
