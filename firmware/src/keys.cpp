#include "keys.h"

#include "config.h"

Action Keys::step(uint8_t i, bool down, uint32_t now) {
  State& s = s_[i];
  Key k = (Key)i;
  if (down != s.raw) {
    s.raw = down;
    s.changedAt = now;
  }
  bool pressedEdge = false, releasedEdge = false;
  if (s.raw != s.stable && now - s.changedAt >= KEY_DEBOUNCE_MS) {
    s.stable = s.raw;
    if (s.stable) pressedEdge = true;
    else releasedEdge = true;
  }

  if (pressedEdge) {
    s.pressedAt = now;
    s.held = false;
    s.repeatAt = now + KEY_REPEAT_DELAY_MS;
    switch (k) {
      case Key::Prev: return Action::Prev;
      case Key::Next: return Action::Next;
      case Key::Mode: return Action::Mode;
      case Key::VolUp: return Action::VolUp;
      case Key::VolDown: return Action::VolDown;
      default: return Action::None;  // PLAY waits to see if it is a hold
    }
  }

  if (releasedEdge) {
    if (k == Key::Play) return s.held ? Action::AskEnd : Action::PlayPause;
    return Action::None;
  }

  if (s.stable) {
    if (k == Key::Play && !s.held && now - s.pressedAt >= KEY_HOLD_MS) {
      s.held = true;
      return Action::AskStart;
    }
    if ((k == Key::VolUp || k == Key::VolDown) && (int32_t)(now - s.repeatAt) >= 0) {
      s.repeatAt = now + KEY_REPEAT_MS;
      return k == Key::VolUp ? Action::VolUp : Action::VolDown;
    }
  }
  return Action::None;
}
