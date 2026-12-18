#include "app.h"

#include <stdio.h>

#include "config.h"

static bool before(uint32_t now, uint32_t until) { return (int32_t)(until - now) > 0; }

void App::begin(uint32_t now) {
  bootAt_ = now;
  lastActive_ = now;
}

void App::send(const char* cmd, const char* arg) {
  if (!send_ || !connected_) return;
  char buf[48];
  if (arg) snprintf(buf, sizeof(buf), "%s\x1F%s", cmd, arg);
  else snprintf(buf, sizeof(buf), "%s", cmd);
  send_(buf);
}

void App::setConnected(bool c, uint32_t now) {
  if (c == connected_) return;
  connected_ = c;
  if (c) {
    everConnected_ = true;
    send("H", "musy\x1F" MUSY_VERSION);
    send("R");  // ask the phone for everything it knows
  } else {
    model.reset();
    volUntil_ = msgUntil_ = 0;
    askOpen_ = false;
  }
  touch(now);
}

void App::onPhoneData(const char* data, uint32_t len, uint32_t now) {
  int oldVol = model.volume;
  uint32_t ch = model.apply(data, len, now);
  if (ch & CH_BAD) return;
  version_++;

  if (ch & CH_MEDIA && model.media.playing) lastActive_ = now;
  if (ch & CH_VOLUME) {
    // Pop up when the volume moves, but not for the first report after connecting.
    if (oldVol >= 0 && (model.volume != oldVol || before(now, volUntil_))) {
      volUntil_ = now + VOLUME_POPUP_MS;
    }
    volShown_ = model.volume;
  }
  if (ch & CH_NOTICE) {
    unread_ = before(now, msgUntil_) ? unread_ + 1 : 1;
    msgUntil_ = now + MESSAGE_POPUP_MS;
  }
  if (ch & CH_ASK) {
    askOpen_ = model.ask.state != AskState::Idle;
  }
}

void App::onAction(Action a, uint32_t now) {
  touch(now);

  // A key press closes a message popup and does nothing else, except volume.
  if (before(now, msgUntil_) && a != Action::VolUp && a != Action::VolDown) {
    msgUntil_ = 0;
    unread_ = 0;
    if (a != Action::AskStart && a != Action::AskEnd) return;
  }

  switch (a) {
    case Action::Mode:
      mode_ = mode_ == Mode::Music ? Mode::Nav : Mode::Music;
      break;
    case Action::PlayPause:
      send("K", "play");
      break;
    case Action::Next:
      send("K", "next");
      break;
    case Action::Prev:
      send("K", "prev");
      break;
    case Action::VolUp:
    case Action::VolDown: {
      bool up = a == Action::VolUp;
      send("K", up ? "vol+" : "vol-");
      // Show a guess right away; the phone's V message corrects it.
      int base = before(now, volUntil_) ? volShown_ : (model.volume < 0 ? 50 : model.volume);
      base += up ? VOLUME_STEP : -VOLUME_STEP;
      volShown_ = base < 0 ? 0 : (base > 100 ? 100 : base);
      volUntil_ = now + VOLUME_POPUP_MS;
      break;
    }
    case Action::AskStart:
      if (!connected_) break;
      send("K", "ask");
      model.ask.state = AskState::Listening;
      model.ask.text[0] = 0;
      model.ask.stampMs = now;
      askOpen_ = true;
      break;
    case Action::AskEnd:
      send("K", "ask-end");
      if (model.ask.state == AskState::Listening) {
        model.ask.state = AskState::Thinking;
        model.ask.stampMs = now;
      }
      break;
    default:
      break;
  }
}

Screen App::screen(uint32_t now) const {
  if (now - bootAt_ < SPLASH_MS || !connected_) return Screen::Boot;

  if (askOpen_) {
    const Ask& k = model.ask;
    if (k.state != AskState::Answer || now - k.stampMs < ASK_ANSWER_MS) return Screen::Ask;
  }
  if (before(now, msgUntil_)) return Screen::Message;
  if (before(now, volUntil_)) return Screen::Volume;

  if (mode_ == Mode::Nav) return model.nav.active ? Screen::Directions : Screen::NoRoute;

  bool playing = model.media.valid && model.media.playing;
  if (!playing && now - lastActive_ >= CLOCK_IDLE_MS && model.clock.valid) return Screen::Clock;
  return model.media.valid ? Screen::NowPlaying : Screen::Idle;
}

bool App::turnAlert(uint32_t now) const {
  Screen s = screen(now);
  if (s != Screen::NowPlaying && s != Screen::Idle && s != Screen::Clock) return false;
  return model.nav.active && model.nav.distM <= TURN_ALERT_M;
}

uint8_t App::contrast(uint32_t now) const {
  int h;
  if (!model.clock.local(now, &h, nullptr, nullptr, nullptr, nullptr)) return CONTRAST_DAY;
  bool night = NIGHT_FROM_HOUR > NIGHT_TO_HOUR ? (h >= NIGHT_FROM_HOUR || h < NIGHT_TO_HOUR)
                                               : (h >= NIGHT_FROM_HOUR && h < NIGHT_TO_HOUR);
  return night ? CONTRAST_NIGHT : CONTRAST_DAY;
}
