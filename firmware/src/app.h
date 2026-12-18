// Screen logic: which view shows when, and what the keys send to the phone.
// No hardware here, so the same code runs in the PC preview (sim/).
#pragma once
#include <stdint.h>

#include "keys.h"
#include "model.h"

enum class Mode : uint8_t { Music, Nav };

enum class Screen : uint8_t {
  Boot,        // splash, or looking for the phone
  NowPlaying,
  Idle,        // connected, nothing to play yet
  Clock,
  Directions,
  NoRoute,
  Volume,
  Message,
  Ask,
};

// Sends one line to the phone (BLE notify). Set by main.
typedef void (*SendFn)(const char* msg);

class App {
 public:
  explicit App(SendFn send = nullptr) : send_(send) {}

  void begin(uint32_t now);
  void setConnected(bool connected, uint32_t now);
  void onPhoneData(const char* data, uint32_t len, uint32_t now);
  void onAction(Action a, uint32_t now);

  Screen screen(uint32_t now) const;
  bool turnAlert(uint32_t now) const;  // banner on top of the music view
  uint8_t contrast(uint32_t now) const;

  bool connected() const { return connected_; }
  bool everConnected() const { return everConnected_; }
  Mode mode() const { return mode_; }
  int volumeShown() const { return volShown_; }
  uint8_t unread() const { return unread_; }
  uint32_t bootAt() const { return bootAt_; }
  uint32_t version() const { return version_; }

  Model model;

 private:
  void send(const char* cmd, const char* arg = nullptr);
  void touch(uint32_t now) { lastActive_ = now; version_++; }

  SendFn send_;
  bool connected_ = false;
  bool everConnected_ = false;
  Mode mode_ = Mode::Music;
  uint32_t bootAt_ = 0;
  uint32_t lastActive_ = 0;   // last key press or last time music played
  uint32_t volUntil_ = 0;
  int volShown_ = 0;
  uint32_t msgUntil_ = 0;
  uint8_t unread_ = 0;
  bool askOpen_ = false;
  uint32_t version_ = 0;
};
