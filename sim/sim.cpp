// PC preview for the Musy screens. Builds the real UI code against the U8g2
// C library and writes each screen to out/*.pbm, plus a few logic checks.
//   make -C sim        (see sim/README.md)

#include <U8g2lib.h>
#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "../firmware/src/app.h"
#include "../firmware/src/config.h"
#include "../firmware/src/keys.h"
#include "../firmware/src/ui.h"

class SimOled : public U8G2 {
 public:
  SimOled() { u8g2_Setup_sh1106_128x64_noname_f(&u8g2, U8G2_R0, u8x8_byte_empty, u8x8_dummy_cb); }
  bool pixel(int x, int y) {
    uint8_t* b = getBufferPtr();
    return b[(y / 8) * 128 + x] & (1 << (y % 8));
  }
};

static SimOled oled;
static std::vector<std::string> sent;
static void capture(const char* m) {
  std::string s(m);
  for (auto& ch : s) if (ch == 0x1F) ch = '|';
  sent.push_back(s);
}

static int failures = 0;
#define CHECK(cond)                                              \
  do {                                                           \
    if (!(cond)) {                                               \
      printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);     \
      failures++;                                                \
    }                                                            \
  } while (0)

static void shot(const App& app, uint32_t now, const char* name) {
  drawUi(oled, app, now);
  char path[128];
  snprintf(path, sizeof(path), "out/%s.pbm", name);
  FILE* f = fopen(path, "w");
  if (!f) { perror(path); return; }
  fprintf(f, "P1\n128 64\n");
  for (int y = 0; y < 64; y++) {
    for (int x = 0; x < 128; x++) fputc(oled.pixel(x, y) ? '1' : '0', f);
    fputc('\n', f);
  }
  fclose(f);
  printf("wrote %s\n", path);
}

// Phone message with '|' standing in for the 0x1F separator.
static void phone(App& app, const char* msg, uint32_t now) {
  std::string s(msg);
  for (auto& ch : s) if (ch == '|') ch = 0x1F;
  app.onPhoneData(s.data(), (uint32_t)s.size(), now);
}

static void checkKeys() {
  Keys k;
  std::vector<Action> got;
  auto emit = [&](Action a) { got.push_back(a); };
  bool down[(int)Key::Count] = {};
  uint32_t t = 0;
  auto run = [&](uint32_t ms) { for (uint32_t e = t + ms; t < e; t += 5) k.update(down, t, emit); };

  // Short PLAY tap -> PlayPause on release.
  down[(int)Key::Play] = true; run(100);
  down[(int)Key::Play] = false; run(100);
  CHECK(got.size() == 1 && got[0] == Action::PlayPause);

  // Hold PLAY -> AskStart, then AskEnd.
  got.clear();
  down[(int)Key::Play] = true; run(900);
  down[(int)Key::Play] = false; run(100);
  CHECK(got.size() == 2 && got[0] == Action::AskStart && got[1] == Action::AskEnd);

  // Bounce shorter than the debounce time is ignored.
  got.clear();
  down[(int)Key::Next] = true; run(10);
  down[(int)Key::Next] = false; run(100);
  CHECK(got.empty());

  // Holding VOL+ repeats.
  got.clear();
  down[(int)Key::VolUp] = true; run(1000);
  down[(int)Key::VolUp] = false; run(100);
  CHECK(got.size() >= 3);
  for (Action a : got) CHECK(a == Action::VolUp);
}

static void checkModel() {
  Model m;
  std::string s = "M\x1F" "Caf\xC3\xA9 \xE2\x80\x9CLive\xE2\x80\x9D \xE0\xA4\x95" "\x1F" "Artist\x1F" "10\x1F" "200\x1F" "1";
  CHECK(m.apply(s.data(), s.size(), 0) == CH_MEDIA);
  CHECK(strcmp(m.media.title, "Caf\xC3\xA9 \"Live\" ?") == 0);
  CHECK(m.media.positionAt(5000) == 15000);
  uint8_t ex = 0;
  CHECK(parseManeuver("roundabout:3", &ex) == Maneuver::Roundabout && ex == 3);
  CHECK(parseManeuver("keep-left", nullptr) == Maneuver::SlightLeft);
  CHECK(parseManeuver("something-new", nullptr) == Maneuver::Straight);
  CHECK(m.apply("Z", 1, 0) & CH_BAD);
  char small[6];
  copyText(small, sizeof(small), "ab\xC3\xA9\xC3\xA9");  // must not split a character
  CHECK(strcmp(small, "ab\xC3\xA9") == 0);
}

int main() {
  checkKeys();
  checkModel();

  App app(capture);
  uint32_t t = 0;
  app.begin(t);
  shot(app, 200, "01-boot");
  t = 4000;
  shot(app, t, "02-looking");

  app.setConnected(true, t);
  CHECK(sent.size() == 2 && sent[1] == "R");
  phone(app, "T|1797605760|330|82", t);  // 18 Dec 2026, 20:26 IST
  phone(app, "V|70", t);
  phone(app, "M|Night Local|Kabir Rao|102|238|1", t);
  CHECK(app.screen(t) == Screen::NowPlaying);
  shot(app, t, "03-now-playing");

  phone(app, "M|A Very Long Song Title That Needs To Scroll|Some Artist feat. Another|5|301|0", t);
  shot(app, t + 4000, "04-now-playing-long-paused");

  app.onAction(Action::VolUp, t);
  CHECK(app.screen(t) == Screen::Volume && app.volumeShown() == 77);
  phone(app, "V|73", t + 100);
  CHECK(app.volumeShown() == 73);
  shot(app, t + 200, "05-volume");
  t += 3000;
  CHECK(app.screen(t) == Screen::NowPlaying);

  phone(app, "M|Night Local|Kabir Rao|102|238|1", t);
  phone(app, "N|left|150|Sector 18 Rd|12|4200|20:38", t);
  CHECK(app.turnAlert(t));
  shot(app, t, "06-turn-alert");

  app.onAction(Action::Mode, t);
  CHECK(app.screen(t) == Screen::Directions);
  phone(app, "N|left|350|Sector 18 Rd|12|4200|20:38", t);
  shot(app, t, "07-directions-left");
  phone(app, "N|slight-right|1200|NH 48 towards Gurugram|25|14800|20:51", t);
  shot(app, t, "08-directions-slight-right");
  phone(app, "N|roundabout:2|80|Rajiv Chowk|3|900|20:29", t);
  shot(app, t, "09-directions-roundabout");
  phone(app, "N|uturn|40|MG Road|6|2100|20:33", t);
  shot(app, t, "10-directions-uturn");
  phone(app, "N|sharp-left|60|Lane 4|2|300|20:28", t);
  shot(app, t, "11-directions-sharp-left");
  phone(app, "N|arrive|20|Home|0|20|20:26", t);
  shot(app, t, "12-directions-arrive");
  phone(app, "E", t);
  shot(app, t, "13-no-route");
  app.onAction(Action::Mode, t);

  phone(app, "G|WhatsApp|Rohan|Reached? Call me", t);
  CHECK(app.screen(t) == Screen::Message);
  shot(app, t, "14-message");
  app.onAction(Action::Next, t + 500);  // closes the popup, does not skip
  CHECK(app.screen(t + 500) == Screen::NowPlaying);
  CHECK(sent.back() != "K|next");

  app.onAction(Action::AskStart, t);
  CHECK(sent.back() == "K|ask");
  shot(app, t + 300, "15-ask-listening");
  app.onAction(Action::AskEnd, t + 2000);
  shot(app, t + 2100, "16-ask-thinking");
  phone(app, "A|3|Playing Kesariya", t + 3000);
  shot(app, t + 3100, "17-ask-answer");
  phone(app, "A|0|", t + 4000);

  phone(app, "M|Night Local|Kabir Rao|102|238|0", t);
  t += CLOCK_IDLE_MS + 5000;
  CHECK(app.screen(t) == Screen::Clock);
  shot(app, t, "18-clock");

  App fresh(capture);
  fresh.begin(0);
  fresh.setConnected(true, 5000);
  shot(fresh, 5000, "19-idle");

  app.setConnected(false, t);
  shot(app, t, "20-phone-lost");

  printf("%s (%d failures)\n", failures ? "FAILED" : "ok", failures);
  return failures ? 1 : 0;
}
