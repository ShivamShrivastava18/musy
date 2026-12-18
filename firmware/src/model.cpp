#include "model.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char SEP = 0x1F;
static const int MAX_FIELDS = 8;

static uint32_t toU32(const char* s) {
  if (!s || !*s) return 0;
  long v = strtol(s, nullptr, 10);
  return v < 0 ? 0 : (uint32_t)v;
}

void copyText(char* dst, size_t cap, const char* src) {
  size_t o = 0;
  const unsigned char* p = (const unsigned char*)(src ? src : "");
  while (*p) {
    uint32_t cp;
    int n;
    if (*p < 0x80) { cp = *p; n = 1; }
    else if ((*p & 0xE0) == 0xC0 && p[1]) { cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); n = 2; }
    else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) { cp = 0x10000; n = 3; }
    else if ((*p & 0xF8) == 0xF0 && p[1] && p[2] && p[3]) { cp = 0x10000; n = 4; }
    else { cp = '?'; n = 1; }
    p += n;
    if (cp < 0x20) cp = ' ';
    // Common punctuation outside Latin-1.
    if (n == 3) {
      const unsigned char* q = p - 3;
      if (q[0] == 0xE2 && q[1] == 0x80) {
        if (q[2] == 0x98 || q[2] == 0x99) cp = '\'';
        else if (q[2] == 0x9C || q[2] == 0x9D) cp = '"';
        else if (q[2] == 0x93 || q[2] == 0x94) cp = '-';
        else if (q[2] == 0xA6) cp = '.';
      }
    }
    if (cp > 0xFF) cp = '?';
    char buf[2];
    int len;
    if (cp < 0x80) { buf[0] = (char)cp; len = 1; }
    else { buf[0] = (char)(0xC0 | (cp >> 6)); buf[1] = (char)(0x80 | (cp & 0x3F)); len = 2; }
    if (o + len + 1 > cap) break;
    memcpy(dst + o, buf, len);
    o += len;
  }
  if (cap) dst[o] = 0;
}

struct ManeuverName { const char* name; Maneuver m; };
static const ManeuverName MANEUVERS[] = {
  {"straight", Maneuver::Straight},     {"depart", Maneuver::Straight},
  {"continue", Maneuver::Straight},     {"left", Maneuver::Left},
  {"right", Maneuver::Right},           {"slight-left", Maneuver::SlightLeft},
  {"slight-right", Maneuver::SlightRight}, {"keep-left", Maneuver::SlightLeft},
  {"keep-right", Maneuver::SlightRight},   {"fork-left", Maneuver::SlightLeft},
  {"fork-right", Maneuver::SlightRight},   {"ramp-left", Maneuver::SlightLeft},
  {"ramp-right", Maneuver::SlightRight},   {"merge", Maneuver::Straight},
  {"sharp-left", Maneuver::SharpLeft},  {"sharp-right", Maneuver::SharpRight},
  {"uturn-left", Maneuver::UTurnLeft},  {"uturn-right", Maneuver::UTurnRight},
  {"uturn", Maneuver::UTurnRight},      {"roundabout", Maneuver::Roundabout},
  {"arrive", Maneuver::Arrive},
};

Maneuver parseManeuver(const char* s, uint8_t* exitOut) {
  if (exitOut) *exitOut = 0;
  if (!s || !*s) return Maneuver::None;
  char name[24];
  size_t i = 0;
  while (s[i] && s[i] != ':' && i < sizeof(name) - 1) { name[i] = s[i]; i++; }
  name[i] = 0;
  if (s[i] == ':' && exitOut) *exitOut = (uint8_t)toU32(s + i + 1);
  for (const auto& e : MANEUVERS)
    if (strcmp(e.name, name) == 0) return e.m;
  return Maneuver::Straight;
}

uint32_t Media::positionAt(uint32_t now) const {
  uint32_t p = posMs;
  if (playing) p += now - stampMs;
  if (durMs && p > durMs) p = durMs;
  return p;
}

bool PhoneClock::local(uint32_t now, int* hour, int* minute, int* wday, int* mday, int* month) const {
  if (!valid) return false;
  time_t t = (time_t)(epoch + (int64_t)tzMin * 60 + (int64_t)((now - stampMs) / 1000));
  struct tm tmv;
  gmtime_r(&t, &tmv);
  if (hour) *hour = tmv.tm_hour;
  if (minute) *minute = tmv.tm_min;
  if (wday) *wday = tmv.tm_wday;
  if (mday) *mday = tmv.tm_mday;
  if (month) *month = tmv.tm_mon;
  return true;
}

void Model::reset() { *this = Model(); }

uint32_t Model::apply(const char* data, size_t len, uint32_t now) {
  char buf[256];
  if (len == 0) return CH_BAD;
  if (len > sizeof(buf) - 1) len = sizeof(buf) - 1;
  memcpy(buf, data, len);
  buf[len] = 0;

  const char* f[MAX_FIELDS];
  int n = 0;
  f[n++] = buf;
  for (size_t i = 0; i < len && n < MAX_FIELDS; i++) {
    if (buf[i] == SEP) {
      buf[i] = 0;
      f[n++] = buf + i + 1;
    }
  }
  for (int i = n; i < MAX_FIELDS; i++) f[i] = "";
  if (strlen(f[0]) != 1) return CH_BAD;

  switch (f[0][0]) {
    case 'M': {  // M title artist pos_s dur_s playing
      char title[sizeof(media.title)];
      copyText(title, sizeof(title), f[1]);
      if (!media.valid || strcmp(title, media.title) != 0) media.titleSinceMs = now;
      memcpy(media.title, title, sizeof(title));
      copyText(media.artist, sizeof(media.artist), f[2]);
      media.posMs = toU32(f[3]) * 1000;
      media.durMs = toU32(f[4]) * 1000;
      media.playing = f[5][0] == '1';
      media.stampMs = now;
      media.valid = true;
      return CH_MEDIA;
    }
    case 'P': {  // P pos_s playing
      media.posMs = toU32(f[1]) * 1000;
      media.playing = f[2][0] == '1';
      media.stampMs = now;
      return CH_MEDIA;
    }
    case 'V': {  // V percent
      uint32_t v = toU32(f[1]);
      volume = (int16_t)(v > 100 ? 100 : v);
      return CH_VOLUME;
    }
    case 'N': {  // N maneuver dist_m road remain_min remain_m eta
      char road[sizeof(nav.road)];
      copyText(road, sizeof(road), f[3]);
      if (!nav.active || strcmp(road, nav.road) != 0) nav.roadSinceMs = now;
      memcpy(nav.road, road, sizeof(road));
      nav.maneuver = parseManeuver(f[1], &nav.exit);
      nav.distM = toU32(f[2]);
      nav.remainMin = (uint16_t)toU32(f[4]);
      nav.remainM = toU32(f[5]);
      copyText(nav.eta, sizeof(nav.eta), f[6]);
      nav.stampMs = now;
      nav.active = true;
      return CH_NAV;
    }
    case 'E':
      nav = Nav();
      return CH_NAV_END;
    case 'T': {  // T epoch tz_min battery
      clock.epoch = (int64_t)strtoll(f[1], nullptr, 10);
      clock.tzMin = (int32_t)strtol(f[2], nullptr, 10);
      clock.stampMs = now;
      clock.valid = clock.epoch > 0;
      uint32_t ch = CH_TIME;
      if (f[3][0]) {
        uint32_t b = toU32(f[3]);
        battery = (int8_t)(b > 100 ? 100 : b);
        ch |= CH_BATTERY;
      }
      return ch;
    }
    case 'B': {  // B battery
      uint32_t b = toU32(f[1]);
      battery = (int8_t)(b > 100 ? 100 : b);
      return CH_BATTERY;
    }
    case 'G': {  // G app sender text
      copyText(notice.app, sizeof(notice.app), f[1]);
      copyText(notice.sender, sizeof(notice.sender), f[2]);
      copyText(notice.text, sizeof(notice.text), f[3]);
      notice.stampMs = now;
      return CH_NOTICE;
    }
    case 'A': {  // A state text
      uint32_t s = toU32(f[1]);
      ask.state = s <= 3 ? (AskState)s : AskState::Idle;
      copyText(ask.text, sizeof(ask.text), f[2]);
      ask.stampMs = now;
      return CH_ASK;
    }
  }
  return CH_BAD;
}
