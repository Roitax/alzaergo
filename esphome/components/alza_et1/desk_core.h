#pragma once
// Platform independent protocol logic for the AlzaErgo ET1 NewGen desk.
// No Arduino/ESPHome dependencies so it can be unit tested on a PC.
//
// Wiring model: the ESP sits between the original control panel and the
// control box. Bytes from the box are forwarded to the panel untouched (by the
// caller). Frames from the panel are forwarded to the box unless an action
// requested by Home Assistant is running, in which case the command byte is
// replaced. If the panel is silent (asleep or unplugged) the core generates
// the request frames itself.
#include <cstddef>
#include <cstdint>

namespace alza_et1_core {

enum Command : uint8_t {
  CMD_STATUS = 0x00,
  CMD_M = 0x01,
  CMD_M1 = 0x02,
  CMD_M2 = 0x04,
  CMD_M3 = 0x08,
  CMD_T = 0x10,
  CMD_UP = 0x20,
  CMD_DOWN = 0x40,
};

enum class ActionKind : uint8_t { NONE, HOLD, TAP, MOVE_TO };
enum class Phase : uint8_t { RUN, UNLOCK, SETTLE };
enum class Result : uint8_t {
  NONE,
  DONE,
  CANCELLED,
  ABORTED_BY_PANEL,
  UNLOCK_FAILED,
  STALLED,
  TIMEOUT,
  DESK_ERROR,
  HEIGHT_UNKNOWN,
};
const char *result_to_string(Result r);

static const uint8_t REQUEST_HEADER = 0xA5;
static const uint8_t RESPONSE_HEADER = 0x5A;
static const size_t REQUEST_SIZE = 5;
static const size_t RESPONSE_SIZE = 6;

char segments_to_char(uint8_t segments);
void build_request(uint8_t command, uint8_t out[REQUEST_SIZE]);

class DeskIO {
 public:
  virtual ~DeskIO() = default;
  virtual void write_box(const uint8_t *data, size_t len) = 0;
};

struct Settings {
  uint32_t response_timeout_ms = 50;   // give up waiting for a reply
  uint32_t request_gap_ms = 2;         // pause between reply and next request
  uint32_t panel_silence_ms = 100;     // panel considered silent after this
  uint32_t unlock_timeout_ms = 6000;   // max time to hold M for unlocking
  uint32_t settle_ms = 400;            // pause after unlocking
  uint32_t max_move_ms = 90000;        // absolute limit for one movement
  uint32_t stall_ms = 4000;            // abort if height does not change
  uint32_t boot_poll_ms = 3000;        // poll the box after boot to get height
  uint32_t after_action_poll_ms = 1500;
  uint32_t moving_window_ms = 700;     // "moving" if height changed recently
  uint32_t preset_start_ms = 2500;     // a preset move may need this long to show up
  int tolerance_mm = 2;
};

class DeskCore {
 public:
  explicit DeskCore(DeskIO *io) : io_(io) {}
  Settings settings;

  // ---- inputs -----------------------------------------------------------
  void on_box_byte(uint8_t b, uint32_t now);
  void on_panel_byte(uint8_t b, uint32_t now);
  void tick(uint32_t now);
  // Level for the KEY line towards the box, given the level from the panel.
  bool key_level(bool panel_key) const;

  // ---- actions ----------------------------------------------------------
  void hold(Command cmd, uint32_t now);                    // until stop() or max_move_ms
  void tap(Command cmd, uint32_t duration_ms, uint32_t now);
  bool move_to(int target_mm, uint32_t now);               // false: height unknown
  void stop(uint32_t now);

  // ---- state ------------------------------------------------------------
  int height_mm() const { return height_mm_; }             // 0 = unknown
  const char *display() const { return display_; }         // e.g. "76.5", "---", ""
  bool locked() const { return locked_; }
  bool timer_indicator() const { return timer_; }
  bool moving(uint32_t now) const;
  int direction(uint32_t now) const;                       // +1 up, -1 down, 0 idle
  bool busy() const { return kind_ != ActionKind::NONE; }
  ActionKind action() const { return kind_; }
  Phase phase() const { return phase_; }
  Result last_result() const { return last_result_; }
  bool box_online(uint32_t now) const;
  uint32_t valid_frames() const { return valid_frames_; }
  uint32_t checksum_errors() const { return checksum_errors_; }

 protected:
  void handle_response_(uint32_t now);
  void update_action_(uint32_t now);
  void finish_(Result r, uint32_t now);
  void start_(ActionKind kind, Command cmd, uint32_t now);
  void send_(uint8_t cmd, uint32_t now);
  uint8_t current_command_() const;
  bool display_fresh_(uint32_t now) const;
  bool panel_active_(uint32_t now) const;
  bool preset_active_(uint32_t now) const;

  DeskIO *io_;

  // response parser
  uint8_t rx_[RESPONSE_SIZE]{};
  size_t rx_len_{0};
  uint32_t last_rx_{0};
  bool have_rx_{false};
  uint32_t valid_frames_{0};
  uint32_t checksum_errors_{0};

  // panel parser
  uint8_t px_[REQUEST_SIZE]{};
  size_t px_len_{0};
  uint32_t px_start_{0};
  uint32_t last_panel_frame_{0};
  bool have_panel_frame_{false};

  // own request generator
  bool started_{false};
  bool awaiting_{false};
  uint32_t last_tx_{0};
  uint32_t poll_until_{0};
  bool poll_active_{false};

  // decoded state
  char display_[5]{0};
  bool display_numeric_{false};
  bool locked_{false};
  bool timer_{false};
  int height_mm_{0};
  int last_delta_{0};
  uint32_t last_height_change_{0};
  bool height_changed_once_{false};

  // action
  ActionKind kind_{ActionKind::NONE};
  Phase phase_{Phase::RUN};
  Command cmd_{CMD_STATUS};
  uint32_t tap_ms_{0};
  int target_mm_{0};
  uint32_t action_start_{0};
  uint32_t phase_start_{0};
  Result last_result_{Result::NONE};
  // A memory button was tapped: the box may be driving the desk on its own.
  bool preset_hint_{false};
  uint32_t preset_start_{0};
  bool stop_tap_{false};  // the running tap is the key press that stops a preset move
};

}  // namespace alza_et1_core
