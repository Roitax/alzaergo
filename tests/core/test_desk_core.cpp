// Host tests for the protocol core. Build: see tests/core/run.sh
#include "../../esphome/components/alza_et1/desk_core.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace alza_et1_core;

static int failures = 0;
#define CHECK(cond) \
  do { \
    if (!(cond)) { \
      printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
      failures++; \
    } \
  } while (0)

static uint8_t seg(int d) {
  static const uint8_t t[] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
  return t[d];
}

// Simulated control box + desk
struct FakeDesk : DeskIO {
  DeskCore core{this};
  uint32_t now = 1000;
  int height = 765;            // mm
  bool locked = false;
  bool answer = true;
  uint32_t m_held_since = 0;
  bool m_held = false;
  int preset_target = 0;       // box driving on its own
  std::vector<uint8_t> last_frame;
  std::vector<uint8_t> commands;  // command byte of every frame received
  int frames = 0;
  uint32_t last_step = 0;
  uint8_t prev_cmd = 0;

  void write_box(const uint8_t *data, size_t len) override {
    last_frame.assign(data, data + len);
    if (len != REQUEST_SIZE || data[0] != 0xA5)
      return;
    frames++;
    uint8_t cmd = data[2];
    commands.push_back(cmd);
    // lock handling: hold M for 3 s toggles the lock
    if (cmd == CMD_M) {
      if (!m_held) {
        m_held = true;
        m_held_since = now;
      } else if (now - m_held_since >= 3000) {
        locked = !locked;
        m_held_since = now + 100000;  // only once per press
      }
    } else {
      m_held = false;
    }
    if (!locked && now - last_step >= 30) {  // roughly 3 cm/s
      const bool edge = cmd != CMD_STATUS && prev_cmd == CMD_STATUS;
      if (preset_target && edge && cmd != CMD_T)
        preset_target = 0;  // any new button press stops a preset move
      else if (cmd == CMD_UP && height < 1280)
        height++, last_step = now;
      else if (cmd == CMD_DOWN && height > 620)
        height--, last_step = now;
      else if (cmd == CMD_M1 && edge)
        preset_target = 1100;
      if (preset_target) {
        if (height < preset_target)
          height++, last_step = now;
        else if (height > preset_target)
          height--, last_step = now;
        else
          preset_target = 0;
      }
    }
    prev_cmd = cmd;
    if (answer)
      respond();
  }

  void respond() {
    uint8_t f[6] = {0x5A, 0, 0, 0, 0x10, 0};
    if (locked) {
      f[1] = f[2] = f[3] = 0x40;
    } else if (height < 1000) {
      f[1] = seg(height / 100);
      f[2] = seg(height / 10 % 10) | 0x80;
      f[3] = seg(height % 10);
    } else {
      int cm = height / 10;
      f[1] = seg(cm / 100);
      f[2] = seg(cm / 10 % 10);
      f[3] = seg(cm % 10);
    }
    f[5] = (uint8_t) (f[1] + f[2] + f[3] + f[4]);
    for (uint8_t b : f)
      core.on_box_byte(b, now);
  }

  void run(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
      now++;
      core.tick(now);
    }
  }
  void panel_frame(uint8_t cmd) {
    uint8_t f[5];
    build_request(cmd, f);
    for (uint8_t b : f)
      core.on_panel_byte(b, now);
  }
};

static void test_parse_height() {
  FakeDesk d;
  const uint8_t f[] = {0x5A, 0x07, 0xFD, 0x6D, 0x10, 0x81};  // 76.5 from the README
  for (uint8_t b : f)
    d.core.on_box_byte(b, d.now);
  CHECK(d.core.height_mm() == 765);
  CHECK(strcmp(d.core.display(), "76.5") == 0);
  const uint8_t g[] = {0x5A, 0x06, 0x5B, 0x3F, 0x10, 0xB0};  // 120
  for (uint8_t b : g)
    d.core.on_box_byte(b, d.now);
  CHECK(d.core.height_mm() == 1200);
  const uint8_t bad[] = {0x5A, 0x06, 0x5B, 0x3F, 0x10, 0xB1};
  for (uint8_t b : bad)
    d.core.on_box_byte(b, d.now);
  CHECK(d.core.checksum_errors() == 1);
  const uint8_t e04[] = {0x5A, 0x79, 0x3F, 0x66, 0x10, 0x2E};
  for (uint8_t b : e04)
    d.core.on_box_byte(b, d.now);
  CHECK(strcmp(d.core.display(), "E04") == 0);
  CHECK(d.core.height_mm() == 1200);  // kept
  const uint8_t lock[] = {0x5A, 0x40, 0x40, 0x40, 0x10, 0xD0};
  for (uint8_t b : lock)
    d.core.on_box_byte(b, d.now);
  CHECK(d.core.locked());
  const uint8_t off[] = {0x5A, 0x00, 0x00, 0x00, 0x00, 0x00};
  for (uint8_t b : off)
    d.core.on_box_byte(b, d.now);
  CHECK(strcmp(d.core.display(), "") == 0);
  // inches: 30.0" = 762 mm
  const uint8_t inch[] = {0x5A, 0x4F, 0xBF, 0x3F, 0x10, (uint8_t) (0x4F + 0xBF + 0x3F + 0x10)};
  for (uint8_t b : inch)
    d.core.on_box_byte(b, d.now);
  CHECK(d.core.height_mm() == 762);
}

static void test_request_frames() {
  uint8_t f[5];
  build_request(CMD_UP, f);
  const uint8_t up[] = {0xA5, 0x00, 0x20, 0x01, 0x21};
  CHECK(memcmp(f, up, 5) == 0);
  build_request(CMD_M3, f);
  const uint8_t m3[] = {0xA5, 0x00, 0x08, 0x01, 0x09};
  CHECK(memcmp(f, m3, 5) == 0);
}

static void test_boot_poll_then_silent() {
  FakeDesk d;
  d.run(1000);
  CHECK(d.core.height_mm() == 765);
  d.run(5000);
  int frames = d.frames;
  d.run(2000);
  CHECK(d.frames == frames);  // no traffic generated while idle
  CHECK(!d.core.key_level(false));
  CHECK(d.core.key_level(true));  // panel key is passed through
}

static void test_panel_passthrough() {
  FakeDesk d;
  d.run(5000);
  d.panel_frame(CMD_DOWN);
  const uint8_t down[] = {0xA5, 0x00, 0x40, 0x01, 0x41};
  CHECK(d.last_frame.size() == 5 && memcmp(d.last_frame.data(), down, 5) == 0);
  // unknown bytes are passed through as well
  d.core.on_panel_byte(0x33, d.now);
  CHECK(d.last_frame.size() == 1 && d.last_frame[0] == 0x33);
}

static void test_move_to_up_and_down() {
  FakeDesk d;
  d.run(500);
  CHECK(d.core.move_to(1100, d.now));
  CHECK(d.core.key_level(false));
  d.run(20000);
  CHECK(!d.core.busy());
  CHECK(d.core.last_result() == Result::DONE);
  CHECK(d.height >= 1090 && d.height <= 1110);
  CHECK(!d.core.key_level(false));
  CHECK(d.core.move_to(720, d.now));
  d.run(20000);
  CHECK(d.core.last_result() == Result::DONE);
  CHECK(d.height >= 715 && d.height <= 722);
}

static void test_move_with_panel_awake_substitutes() {
  FakeDesk d;
  d.run(500);
  CHECK(d.core.move_to(800, d.now));
  // panel keeps sending status every 7 ms; core must replace it with UP
  for (int i = 0; i < 100; i++) {
    d.run(7);
    d.panel_frame(CMD_STATUS);
    if (!d.core.busy())
      break;
    CHECK(d.last_frame[2] == CMD_UP);
  }
  CHECK(d.height > 765);
}

static void test_panel_button_aborts() {
  FakeDesk d;
  d.run(500);
  d.core.move_to(1200, d.now);
  d.run(500);
  d.panel_frame(CMD_DOWN);
  CHECK(!d.core.busy());
  CHECK(d.core.last_result() == Result::ABORTED_BY_PANEL);
  CHECK(d.last_frame[2] == CMD_DOWN);
}

static void test_unlock_then_move() {
  FakeDesk d;
  d.locked = true;
  d.run(500);
  CHECK(d.core.locked());
  d.height = 765;
  // height is unknown while locked from boot
  CHECK(!d.core.move_to(900, d.now));
  CHECK(d.core.last_result() == Result::HEIGHT_UNKNOWN);
  // a tap unlocks first, then presses the button
  d.core.tap(CMD_M1, 300, d.now);
  d.run(3200);
  CHECK(!d.locked);
  d.run(30000);
  CHECK(d.core.last_result() == Result::DONE);
  CHECK(d.height == 1100);  // preset reached, core kept polling while moving
  CHECK(d.core.height_mm() == 1100);
}

static void test_stop_preset_move() {
  FakeDesk d;
  d.run(500);
  d.core.tap(CMD_M1, 300, d.now);
  d.run(2000);
  CHECK(d.preset_target == 1100);
  CHECK(d.core.moving(d.now));
  d.core.stop(d.now);
  d.run(1000);
  CHECK(d.preset_target == 0);
  int h = d.height;
  d.run(3000);
  CHECK(d.height == h);
}

static void test_stop_preset_before_motion_is_visible() {
  FakeDesk d;
  d.height = 1000;  // whole centimetres on the display from here on
  d.run(500);
  d.core.tap(CMD_M1, 300, d.now);
  d.run(10);
  CHECK(d.preset_target == 1100);
  d.core.stop(d.now);
  d.run(1000);
  CHECK(d.preset_target == 0);
  int h = d.height;
  d.run(3000);
  CHECK(d.height == h);
}

static void test_move_to_current_height_stops_preset() {
  FakeDesk d;
  d.run(500);
  d.core.tap(CMD_M1, 300, d.now);
  d.run(2000);
  CHECK(d.preset_target == 1100);
  CHECK(d.core.move_to(d.core.height_mm(), d.now));
  d.run(1000);
  CHECK(d.preset_target == 0);
  int h = d.height;
  d.run(3000);
  CHECK(d.height == h);
  // without a preset move nothing is sent at all
  int frames = d.frames;
  d.run(3000);
  CHECK(d.core.move_to(d.core.height_mm(), d.now));
  CHECK(d.core.last_result() == Result::DONE);
  CHECK(!d.core.busy());
  d.run(100);
  CHECK(d.frames == frames);
}

static void test_stop_preset_started_on_panel() {
  FakeDesk d;
  d.run(500);
  for (int i = 0; i < 20; i++) {  // M1 held on the panel for a moment
    d.panel_frame(CMD_M1);
    d.run(7);
  }
  for (int i = 0; i < 280; i++) {  // panel idles, desk drives on its own
    d.panel_frame(CMD_STATUS);
    d.run(7);
  }
  CHECK(d.preset_target == 1100);
  d.core.stop(d.now);
  for (int i = 0; i < 100; i++) {
    d.panel_frame(CMD_STATUS);
    d.run(7);
  }
  CHECK(d.preset_target == 0);
}

static void test_stop_preset_after_unlock() {
  FakeDesk d;
  d.locked = true;
  d.height = 1000;
  d.run(500);
  d.core.tap(CMD_M1, 300, d.now);
  while (d.core.busy())
    d.run(1);
  CHECK(!d.locked);
  CHECK(d.preset_target == 1100);
  d.run(200);
  d.core.stop(d.now);
  d.run(1000);
  CHECK(d.preset_target == 0);
}

static void test_stop_while_unlocking_does_not_move() {
  FakeDesk d;
  d.locked = true;
  d.run(500);
  d.core.tap(CMD_M1, 300, d.now);
  d.run(1000);
  CHECK(d.core.phase() == Phase::UNLOCK);
  d.core.stop(d.now);
  CHECK(!d.core.busy());
  d.run(5000);
  CHECK(d.locked);
  CHECK(d.height == 765);
}

static void test_t_button_keeps_preset_state() {
  FakeDesk d;
  d.run(500);
  d.core.tap(CMD_M1, 300, d.now);
  d.run(2000);
  d.core.tap(CMD_T, 300, d.now);
  d.run(500);
  CHECK(d.preset_target == 1100);
  d.core.stop(d.now);
  d.run(1000);
  CHECK(d.preset_target == 0);
}

static void test_double_stop_still_stops_preset() {
  FakeDesk d;
  d.run(500);
  d.core.tap(CMD_M1, 300, d.now);
  d.run(10);
  d.core.stop(d.now);
  d.run(20);
  d.core.stop(d.now);
  d.run(1000);
  CHECK(d.preset_target == 0);
  CHECK(!d.core.busy());
  // a later stop with nothing running does nothing
  int frames = d.frames;
  d.run(3000);
  frames = d.frames;
  d.core.stop(d.now);
  d.run(200);
  CHECK(d.frames == frames);
}

static void test_hot_aborts_move() {
  FakeDesk d;
  d.run(500);
  d.answer = false;
  d.core.move_to(1000, d.now);
  d.run(100);
  CHECK(d.core.busy());
  const uint8_t hot[] = {0x5A, 0x76, 0x5c, 0x78, 0x10, (uint8_t) (0x76 + 0x5c + 0x78 + 0x10)};
  for (uint8_t b : hot)
    d.core.on_box_byte(b, d.now);
  d.run(5);
  CHECK(!d.core.busy());
  CHECK(d.core.last_result() == Result::DESK_ERROR);
}

static void test_stall_and_silent_box() {
  FakeDesk d;
  d.run(500);
  d.height = 1280;  // already at the top according to the desk
  d.respond();
  d.core.move_to(1300, d.now);
  d.run(6000);
  CHECK(d.core.last_result() == Result::STALLED);

  FakeDesk e;
  e.run(500);
  e.answer = false;
  e.core.move_to(1000, e.now);
  e.run(6000);
  CHECK(!e.core.busy());
  CHECK(e.core.last_result() == Result::STALLED);
}

static void test_hold_and_stop() {
  FakeDesk d;
  d.run(500);
  d.core.hold(CMD_UP, d.now);
  d.run(1000);
  CHECK(d.height > 765);
  d.core.stop(d.now);
  CHECK(!d.core.busy());
  int h = d.height;
  d.run(2000);
  CHECK(d.height == h);
  CHECK(d.commands.back() == CMD_STATUS);
}

int main() {
  test_parse_height();
  test_request_frames();
  test_boot_poll_then_silent();
  test_panel_passthrough();
  test_move_to_up_and_down();
  test_move_with_panel_awake_substitutes();
  test_panel_button_aborts();
  test_unlock_then_move();
  test_stop_preset_move();
  test_stop_preset_before_motion_is_visible();
  test_move_to_current_height_stops_preset();
  test_stop_preset_started_on_panel();
  test_stop_preset_after_unlock();
  test_stop_while_unlocking_does_not_move();
  test_t_button_keeps_preset_state();
  test_double_stop_still_stops_preset();
  test_hot_aborts_move();
  test_stall_and_silent_box();
  test_hold_and_stop();
  if (failures) {
    printf("%d check(s) failed\n", failures);
    return 1;
  }
  printf("all tests passed\n");
  return 0;
}
