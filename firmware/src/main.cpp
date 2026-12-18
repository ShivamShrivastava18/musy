// Musy: handlebar music and directions display.
// ESP32-C3 Super Mini + 1.3" SH1106 OLED + six keys. Talks to the phone over BLE.

#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

#include "app.h"
#include "config.h"
#include "keys.h"
#include "ble_link.h"
#include "ui.h"

#if OLED_FLIP
#define OLED_ROTATION U8G2_R2
#else
#define OLED_ROTATION U8G2_R0
#endif

static U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(OLED_ROTATION, U8X8_PIN_NONE, PIN_SCL, PIN_SDA);

static const uint8_t KEY_PINS[(int)Key::Count] = {
    PIN_KEY_PREV, PIN_KEY_PLAY, PIN_KEY_NEXT, PIN_KEY_VOLDN, PIN_KEY_MODE, PIN_KEY_VOLUP,
};

static App app(blelink::send);
static Keys keys;

static uint32_t lastDraw = 0;
static uint32_t drawnVersion = 0xFFFFFFFF;
static Screen drawnScreen = Screen::Boot;
static bool drawnAlert = false;
static bool moving = true;
static uint8_t contrast = 0;

void setup() {
#if MUSY_DEBUG
  Serial.begin(115200);
#endif
  for (uint8_t pin : KEY_PINS) pinMode(pin, INPUT_PULLUP);

  oled.setBusClock(OLED_I2C_HZ);
  oled.begin();
  oled.enableUTF8Print();

  uint32_t now = millis();
  app.begin(now);
  drawUi(oled, app, now);
  oled.sendBuffer();

  blelink::begin();
#if MUSY_DEBUG
  Serial.println("[musy] v" MUSY_VERSION " up");
#endif
}

void loop() {
  uint32_t now = millis();

  // Keys
  bool down[(int)Key::Count];
  for (int i = 0; i < (int)Key::Count; i++) down[i] = digitalRead(KEY_PINS[i]) == LOW;
  keys.update(down, now, [&](Action a) { app.onAction(a, now); });

  // Phone
  app.setConnected(blelink::connected(), now);
  char buf[LINK_MAX_MSG];
  size_t n;
  int budget = 8;
  while (budget-- > 0 && (n = blelink::poll(buf, sizeof(buf))) > 0) {
#if MUSY_DEBUG
    Serial.printf("[ble] <- %.*s\n", (int)n, buf);
#endif
    app.onPhoneData(buf, n, now);
  }

  // Screen: redraw on change, ~25 fps while something moves, else once a second.
  Screen s = app.screen(now);
  bool alert = app.turnAlert(now);
  uint32_t every = moving ? 40 : 1000;
  if (app.version() != drawnVersion || s != drawnScreen || alert != drawnAlert ||
      now - lastDraw >= every) {
    uint8_t c = app.contrast(now);
    if (c != contrast) {
      oled.setContrast(c);
      contrast = c;
    }
    moving = drawUi(oled, app, now);
    oled.sendBuffer();
    lastDraw = now;
    drawnVersion = app.version();
    drawnScreen = s;
    drawnAlert = alert;
  }

  delay(5);
}
