// Turns raw key levels into actions: click, hold to ask, repeat on volume.
#pragma once
#include <stdint.h>

enum class Key : uint8_t { Prev, Play, Next, VolDown, Mode, VolUp, Count };

enum class Action : uint8_t {
  None,
  Prev,
  Next,
  PlayPause,
  AskStart,  // PLAY held
  AskEnd,    // PLAY released after a hold
  VolUp,
  VolDown,
  Mode,
};

class Keys {
 public:
  // down[i] is true while key i is pressed. Returns at most one action per
  // key per call through the callback.
  template <typename F>
  void update(const bool* down, uint32_t now, F&& emit) {
    for (uint8_t i = 0; i < (uint8_t)Key::Count; i++) {
      Action a = step(i, down[i], now);
      if (a != Action::None) emit(a);
    }
  }

 private:
  struct State {
    bool raw = false;
    bool stable = false;
    uint32_t changedAt = 0;
    uint32_t pressedAt = 0;
    uint32_t repeatAt = 0;
    bool held = false;
  };
  State s_[(uint8_t)Key::Count];
  Action step(uint8_t i, bool down, uint32_t now);
};
