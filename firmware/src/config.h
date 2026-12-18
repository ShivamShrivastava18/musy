// Hardware and timing settings for Musy.
#pragma once

#define MUSY_VERSION "0.1.0"
#define MUSY_BLE_NAME "Musy"

// OLED (SH1106, I2C)
#define PIN_SDA 8
#define PIN_SCL 9
#define OLED_I2C_HZ 400000
// Set to 1 if the screen is mounted upside down.
#define OLED_FLIP 0

// Keys, wired to GND, internal pull-ups.
#define PIN_KEY_PREV 0
#define PIN_KEY_PLAY 1
#define PIN_KEY_NEXT 3
#define PIN_KEY_VOLDN 4
#define PIN_KEY_MODE 10
#define PIN_KEY_VOLUP 5

// Key timing (ms)
#define KEY_DEBOUNCE_MS 25
#define KEY_HOLD_MS 600        // hold PLAY this long to ask
#define KEY_REPEAT_DELAY_MS 450
#define KEY_REPEAT_MS 180

// Screen timing (ms)
#define SPLASH_MS 1500
#define VOLUME_POPUP_MS 2000
#define MESSAGE_POPUP_MS 5000
#define ASK_ANSWER_MS 4000
#define CLOCK_IDLE_MS 60000    // nothing playing this long -> clock
#define TURN_ALERT_M 200       // music view shows the turn banner under this
#define VOLUME_STEP 7          // guess per key press until the phone reports back

// Night dimming (local hours, needs time from the phone)
#define NIGHT_FROM_HOUR 19
#define NIGHT_TO_HOUR 6
#define CONTRAST_DAY 255
#define CONTRAST_NIGHT 20

// Require BLE pairing before the phone may write.
#define BLE_REQUIRE_PAIRING 1
