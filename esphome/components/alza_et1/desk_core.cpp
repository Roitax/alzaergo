#include "desk_core.h"
#include <cstring>

namespace alza_et1_core {

const char *result_to_string(Result r) {
  switch (r) {
    case Result::NONE: return "none";
    case Result::DONE: return "done";
    case Result::CANCELLED: return "cancelled";
    case Result::ABORTED_BY_PANEL: return "aborted by panel button";
    case Result::UNLOCK_FAILED: return "unlock failed";
    case Result::STALLED: return "stalled (height not changing)";
    case Result::TIMEOUT: return "timeout";
    case Result::DESK_ERROR: return "desk reports an error";
    case Result::HEIGHT_UNKNOWN: return "height unknown";
  }
  return "?";
}

char segments_to_char(uint8_t segments) {
  switch (segments & 0x7f) {  // top bit is the decimal point
    case 0x3f: return '0';
    case 0x06: return '1';
    case 0x5b: return '2';
    case 0x4f: return '3';
    case 0x66: return '4';
    case 0x6d: return '5';
    case 0x7d: return '6';
    case 0x07: return '7';
    case 0x7f: return '8';
    case 0x6f: return '9';
    case 0x40: return '-';
    case 0x79: return 'E';
    case 0x50: return 'r';
    case 0x31: return 'T';
    case 0x76: return 'H';
    case 0x5c: return 'o';
    case 0x78: return 't';
    case 0x74: return 'h';
    case 0x71: return 'F';
    case 0x00: return ' ';
  }
  return '?';
}

void build_request(uint8_t command, uint8_t out[REQUEST_SIZE]) {
  out[0] = REQUEST_HEADER;
  out[1] = 0x00;
  out[2] = command;
  out[3] = 0x01;
  out[4] = (uint8_t) (out[1] + out[2] + out[3]);
}

// ---------------------------------------------------------------- box side

void DeskCore::on_box_byte(uint8_t b, uint32_t now) {
  if (rx_len_ == 0 && b != RESPONSE_HEADER)
    return;  // wait for the start of a frame
  rx_[rx_len_++] = b;
  if (rx_len_ < RESPONSE_SIZE)
    return;
  rx_len_ = 0;
  awaiting_ = false;
  uint8_t sum = (uint8_t) (rx_[1] + rx_[2] + rx_[3] + rx_[4]);
  if (sum != rx_[5]) {
    checksum_errors_++;
    return;
  }
  valid_frames_++;
  last_rx_ = now;
  have_rx_ = true;
  handle_response_(now);
}

void DeskCore::handle_response_(uint32_t now) {
  const uint8_t d0 = rx_[1], d1 = rx_[2], d2 = rx_[3], flags = rx_[4];
  timer_ = (flags & 0x01) != 0;
  const bool display_on = (flags & 0x10) != 0;

  if (!display_on) {
    display_[0] = 0;
    display_numeric_ = false;
    // "locked_" is kept: the box does not tell us while the display is off
    return;
  }

  size_t p = 0;
  char c0 = segments_to_char(d0), c1 = segments_to_char(d1), c2 = segments_to_char(d2);
  if (c0 == '5' && c1 == '-')
    c0 = 'S';  // settings / preset mode, "S-"
  display_[p++] = c0;
  display_[p++] = c1;
  const bool dp = (d1 & 0x80) != 0;
  if (dp)
    display_[p++] = '.';
  display_[p++] = c2;
  display_[p] = 0;

  locked_ = (c0 == '-' && c1 == '-' && c2 == '-');
  auto digit = [](char c) { return c >= '0' && c <= '9'; };
  display_numeric_ = digit(c0) && digit(c1) && digit(c2);
  if (!display_numeric_)
    return;

  int value = (c0 - '0') * 100 + (c1 - '0') * 10 + (c2 - '0');
  int mm;
  if (dp) {
    // "76.5": tenths. Below 60.0 the desk is set to inches (24.4" .. 50.4").
    mm = (value < 600) ? (value * 254 + 50) / 100 : value;
  } else {
    mm = value * 10;  // "101" cm
  }
  if (mm < 500 || mm > 1400)
    return;  // not a plausible height (e.g. a settings value)
  if (mm != height_mm_) {
    if (height_mm_ != 0) {
      last_delta_ = mm > height_mm_ ? 1 : -1;
      last_height_change_ = now;
      height_changed_once_ = true;
    }
    height_mm_ = mm;
  }
}

bool DeskCore::display_fresh_(uint32_t now) const { return have_rx_ && (uint32_t) (now - last_rx_) < 300; }
bool DeskCore::box_online(uint32_t now) const { return have_rx_ && (uint32_t) (now - last_rx_) < 1000; }

bool DeskCore::moving(uint32_t now) const {
  return height_changed_once_ && (uint32_t) (now - last_height_change_) < settings.moving_window_ms;
}
int DeskCore::direction(uint32_t now) const { return moving(now) ? last_delta_ : 0; }

// -------------------------------------------------------------- panel side

bool DeskCore::panel_active_(uint32_t now) const {
  return have_panel_frame_ && (uint32_t) (now - last_panel_frame_) < settings.panel_silence_ms;
}

void DeskCore::on_panel_byte(uint8_t b, uint32_t now) {
  if (px_len_ == 0) {
    if (b != REQUEST_HEADER) {
      // Not a frame we know. Stay transparent unless we are in control.
      if (!busy())
        io_->write_box(&b, 1);
      return;
    }
    px_start_ = now;
  }
  px_[px_len_++] = b;
  if (px_len_ < REQUEST_SIZE)
    return;
  px_len_ = 0;

  const bool valid = px_[4] == (uint8_t) (px_[1] + px_[2] + px_[3]);
  if (valid) {
    last_panel_frame_ = now;
    have_panel_frame_ = true;
    // A real button on the panel always wins over Home Assistant.
    if (busy() && px_[2] != CMD_STATUS)
      finish_(Result::ABORTED_BY_PANEL, now);
    // Remember preset moves started on the panel so that stop() can end them.
    if (px_[2] == CMD_M1 || px_[2] == CMD_M2 || px_[2] == CMD_M3) {
      preset_hint_ = true;
      preset_start_ = now;
    } else if (px_[2] != CMD_STATUS && px_[2] != CMD_T) {
      preset_hint_ = false;  // any other button stops a preset move
    }
  }
  if (busy()) {
    send_(current_command_(), now);
  } else {
    io_->write_box(px_, REQUEST_SIZE);
    awaiting_ = true;
    last_tx_ = now;
  }
}

// ---------------------------------------------------------------- actions

uint8_t DeskCore::current_command_() const {
  if (kind_ == ActionKind::NONE)
    return CMD_STATUS;
  switch (phase_) {
    case Phase::UNLOCK: return CMD_M;
    case Phase::SETTLE: return CMD_STATUS;
    case Phase::RUN: return cmd_;
  }
  return CMD_STATUS;
}

bool DeskCore::key_level(bool panel_key) const {
  if (busy())
    return current_command_() != CMD_STATUS;
  return panel_key;
}

void DeskCore::send_(uint8_t cmd, uint32_t now) {
  uint8_t frame[REQUEST_SIZE];
  build_request(cmd, frame);
  io_->write_box(frame, REQUEST_SIZE);
  awaiting_ = true;
  last_tx_ = now;
}

void DeskCore::start_(ActionKind kind, Command cmd, uint32_t now) {
  kind_ = kind;
  cmd_ = cmd;
  phase_ = Phase::RUN;
  action_start_ = now;
  phase_start_ = now;
  last_result_ = Result::NONE;
  stop_tap_ = false;
}

void DeskCore::finish_(Result r, uint32_t now) {
  kind_ = ActionKind::NONE;
  phase_ = Phase::RUN;
  last_result_ = r;
  poll_until_ = now + settings.after_action_poll_ms;
  poll_active_ = true;
}

bool DeskCore::preset_active_(uint32_t now) const {
  // Height changes only show up after a while (1 cm steps above 100 cm), so
  // right after the button press we have to assume the desk is moving.
  return preset_hint_ && ((uint32_t) (now - preset_start_) < settings.preset_start_ms || moving(now));
}

void DeskCore::hold(Command cmd, uint32_t now) {
  preset_hint_ = false;  // any held button stops a preset move anyway
  start_(ActionKind::HOLD, cmd, now);
}

void DeskCore::tap(Command cmd, uint32_t duration_ms, uint32_t now) {
  start_(ActionKind::TAP, cmd, now);
  tap_ms_ = duration_ms;
  // A memory button only counts as a preset move once it is really pressed
  // (see update_action_), T never stops one, every other button does.
  if (cmd != CMD_T)
    preset_hint_ = false;
}

bool DeskCore::move_to(int target_mm, uint32_t now) {
  if (height_mm_ == 0) {
    last_result_ = Result::HEIGHT_UNKNOWN;
    return false;
  }
  int diff = target_mm - height_mm_;
  if (diff >= -settings.tolerance_mm && diff <= settings.tolerance_mm) {
    // Already there. A preset move that is still running has to be stopped,
    // otherwise the desk would drive away from the requested height.
    const bool preset = preset_active_(now);
    stop(now);
    if (!preset)
      last_result_ = Result::DONE;
    return true;
  }
  preset_hint_ = false;  // the held direction button stops a preset move
  start_(ActionKind::MOVE_TO, diff > 0 ? CMD_UP : CMD_DOWN, now);
  target_mm_ = target_mm;
  return true;
}

void DeskCore::stop(uint32_t now) {
  if (busy() && stop_tap_)
    return;  // already stopping; do not cancel the key press that does it
  const bool was_busy = busy();
  if (was_busy)
    finish_(Result::CANCELLED, now);
  // After a memory button the box drives the desk on its own. The manual says
  // any button (except T) stops it, so we tap one briefly.
  const bool preset = preset_active_(now);
  preset_hint_ = false;
  if (preset) {
    tap(CMD_UP, 120, now);
    stop_tap_ = true;
    if (was_busy) {
      // A button was held until just now. Release it briefly first so the box
      // sees the tap as a new key press.
      phase_ = Phase::SETTLE;
      phase_start_ = now - (settings.settle_ms > 60 ? settings.settle_ms - 60 : 0);
    }
  }
}

void DeskCore::update_action_(uint32_t now) {
  if (kind_ == ActionKind::NONE)
    return;
  const bool fresh = display_fresh_(now);

  switch (phase_) {
    case Phase::UNLOCK:
      if (fresh && !locked_) {
        phase_ = Phase::SETTLE;
        phase_start_ = now;
      } else if ((uint32_t) (now - phase_start_) > settings.unlock_timeout_ms) {
        finish_(Result::UNLOCK_FAILED, now);
      }
      return;
    case Phase::SETTLE:
      if ((uint32_t) (now - phase_start_) >= settings.settle_ms) {
        phase_ = Phase::RUN;
        phase_start_ = now;
      }
      return;
    case Phase::RUN:
      break;
  }

  if (fresh && locked_) {
    // Safety standby ("---"): hold M until the display changes.
    phase_ = Phase::UNLOCK;
    phase_start_ = now;
    return;
  }

  const uint32_t in_phase = now - phase_start_;
  switch (kind_) {
    case ActionKind::TAP:
      // The grace period for a preset move starts when the button is really
      // pressed, which can be seconds after tap() if the desk was locked.
      if (cmd_ == CMD_M1 || cmd_ == CMD_M2 || cmd_ == CMD_M3) {
        preset_hint_ = true;
        preset_start_ = now;
      }
      if (in_phase >= tap_ms_)
        finish_(Result::DONE, now);
      break;
    case ActionKind::HOLD:
      if (in_phase > settings.max_move_ms)
        finish_(Result::TIMEOUT, now);
      break;
    case ActionKind::MOVE_TO: {
      if (fresh && display_[0] == 'E') {
        finish_(Result::DESK_ERROR, now);
        break;
      }
      if (fresh && display_[0] == 'H' && (display_[2] == 't' || display_[2] == 'T')) {
        finish_(Result::DESK_ERROR, now);  // "HOT"
        break;
      }
      const bool reached = (cmd_ == CMD_UP) ? height_mm_ >= target_mm_ - settings.tolerance_mm
                                            : height_mm_ <= target_mm_ + settings.tolerance_mm;
      if (reached) {
        finish_(Result::DONE, now);
        break;
      }
      uint32_t since_progress = in_phase;
      if (height_changed_once_ && (uint32_t) (now - last_height_change_) < since_progress)
        since_progress = now - last_height_change_;
      if (since_progress > settings.stall_ms) {
        finish_(Result::STALLED, now);
        break;
      }
      if ((uint32_t) (now - action_start_) > settings.max_move_ms)
        finish_(Result::TIMEOUT, now);
      break;
    }
    case ActionKind::NONE:
      break;
  }
}

void DeskCore::tick(uint32_t now) {
  if (!started_) {
    started_ = true;
    poll_until_ = now + settings.boot_poll_ms;
    poll_active_ = true;
  }

  // drop half received panel frames
  if (px_len_ > 0 && (uint32_t) (now - px_start_) > 30) {
    if (!busy())
      io_->write_box(px_, px_len_);
    px_len_ = 0;
  }
  // drop half received box frames
  if (rx_len_ > 0 && awaiting_ && (uint32_t) (now - last_tx_) > settings.response_timeout_ms)
    rx_len_ = 0;

  update_action_(now);
  if (preset_hint_ && !preset_active_(now) && !busy())
    preset_hint_ = false;  // preset move is over

  if (poll_active_ && (int32_t) (poll_until_ - now) <= 0)
    poll_active_ = false;
  // keep watching while the desk drives itself to a preset
  const bool want_tx = busy() || poll_active_ || moving(now);
  if (!want_tx || panel_active_(now))
    return;
  if (awaiting_) {
    if ((uint32_t) (now - last_tx_) < settings.response_timeout_ms)
      return;
    awaiting_ = false;
  } else if (have_rx_ && (uint32_t) (now - last_rx_) < settings.request_gap_ms) {
    return;
  }
  send_(current_command_(), now);
}

}  // namespace alza_et1_core
