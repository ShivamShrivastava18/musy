// What Musy knows about the phone: song, volume, route, time, messages.
// Filled from the BLE messages described in docs/protocol.md.
#pragma once
#include <stddef.h>
#include <stdint.h>

enum class Maneuver : uint8_t {
  None,
  Straight,
  Left,
  Right,
  SlightLeft,
  SlightRight,
  SharpLeft,
  SharpRight,
  UTurnLeft,
  UTurnRight,
  Roundabout,
  Arrive,
};

Maneuver parseManeuver(const char* s, uint8_t* exitOut);

struct Media {
  bool valid = false;
  bool playing = false;
  char title[96] = "";
  char artist[64] = "";
  uint32_t posMs = 0;
  uint32_t durMs = 0;
  uint32_t stampMs = 0;      // when posMs was reported
  uint32_t titleSinceMs = 0; // when the title last changed (for scrolling)

  uint32_t positionAt(uint32_t now) const;
};

struct Nav {
  bool active = false;
  Maneuver maneuver = Maneuver::None;
  uint8_t exit = 0;          // roundabout exit number, 0 if unknown
  uint32_t distM = 0;        // to the next turn
  char road[48] = "";
  uint16_t remainMin = 0;
  uint32_t remainM = 0;
  char eta[6] = "";          // "20:38"
  uint32_t stampMs = 0;
  uint32_t roadSinceMs = 0;
};

struct PhoneClock {
  bool valid = false;
  int64_t epoch = 0;         // UTC seconds at stampMs
  int32_t tzMin = 0;
  uint32_t stampMs = 0;

  // Local time now; false if unknown.
  bool local(uint32_t now, int* hour, int* minute, int* wday, int* mday, int* month) const;
};

struct Notice {
  char app[16] = "";
  char sender[40] = "";
  char text[96] = "";
  uint32_t stampMs = 0;
};

enum class AskState : uint8_t { Idle = 0, Listening = 1, Thinking = 2, Answer = 3 };

struct Ask {
  AskState state = AskState::Idle;
  char text[64] = "";
  uint32_t stampMs = 0;
};

// Bits returned by Model::apply so the app can react.
enum : uint32_t {
  CH_NONE = 0,
  CH_MEDIA = 1 << 0,
  CH_VOLUME = 1 << 1,
  CH_NAV = 1 << 2,
  CH_NAV_END = 1 << 3,
  CH_TIME = 1 << 4,
  CH_NOTICE = 1 << 5,
  CH_ASK = 1 << 6,
  CH_BATTERY = 1 << 7,
  CH_BAD = 1u << 31,
};

struct Model {
  Media media;
  Nav nav;
  PhoneClock clock;
  Notice notice;
  Ask ask;
  int16_t volume = -1;       // 0..100, -1 unknown
  int8_t battery = -1;       // phone battery %, -1 unknown

  // Apply one message from the phone. Returns CH_* bits.
  uint32_t apply(const char* data, size_t len, uint32_t now);
  void reset();
};

// Copy UTF-8 text into a fixed buffer, keeping only what the OLED fonts can
// draw (Latin-1). Other characters become '?'. Never cuts a character in half.
void copyText(char* dst, size_t cap, const char* src);
