#include "alza_et1.h"
#include "esphome/core/log.h"
#include <cmath>

namespace esphome {
namespace alza_et1 {

static const char *const TAG = "alza_et1";
using namespace alza_et1_core;

void AlzaET1Component::setup() {
  this->key_pin_->setup();
  this->key_pin_->digital_write(false);
  if (this->panel_key_pin_ != nullptr)
    this->panel_key_pin_->setup();
  // One request/response cycle takes about 7 ms, so the default 16 ms loop
  // interval is too slow.
  this->high_freq_.start();
}

void AlzaET1Component::dump_config() {
  ESP_LOGCONFIG(TAG, "AlzaErgo ET1:");
  LOG_PIN("  KEY pin (to box): ", this->key_pin_);
  LOG_PIN("  KEY pin (from panel): ", this->panel_key_pin_);
  ESP_LOGCONFIG(TAG, "  Original panel connected through: %s", YESNO(this->panel_ != nullptr));
  ESP_LOGCONFIG(TAG, "  Max move time: %u ms", (unsigned) this->core_.settings.max_move_ms);
  ESP_LOGCONFIG(TAG, "  Frames ok / checksum errors: %u / %u", (unsigned) this->core_.valid_frames(),
                (unsigned) this->core_.checksum_errors());
}

void AlzaET1Component::write_box(const uint8_t *data, size_t len) { this->box_->write_array(data, len); }

void AlzaET1Component::loop() {
  uint8_t b;
  // box -> panel: forward untouched and decode on the way
  while (this->box_->available() && this->box_->read_byte(&b)) {
    if (this->panel_ != nullptr)
      this->panel_->write_byte(b);
    this->core_.on_box_byte(b, millis());
  }
  // panel -> box: the core decides whether to forward or replace
  if (this->panel_ != nullptr) {
    while (this->panel_->available() && this->panel_->read_byte(&b))
      this->core_.on_panel_byte(b, millis());
  }
  const uint32_t now = millis();
  this->core_.tick(now);

  const bool panel_key = this->panel_key_pin_ != nullptr && this->panel_key_pin_->digital_read();
  const bool key = this->core_.key_level(panel_key);
  if (key != this->key_state_) {
    this->key_state_ = key;
    this->key_pin_->digital_write(key);
  }

  // ---- publish ----
  const int height = this->core_.height_mm();
  if (height != 0 && height != this->published_height_) {
    this->published_height_ = height;
    if (this->height_sensor_ != nullptr)
      this->height_sensor_->publish_state(height / 10.0f);
  }
  if (this->display_sensor_ != nullptr && now - this->last_display_publish_ >= 250 &&
      this->published_display_ != this->core_.display()) {
    this->published_display_ = this->core_.display();
    this->last_display_publish_ = now;
    this->display_sensor_->publish_state(this->published_display_);
  }
  const bool busy = this->core_.busy();
  if (this->was_busy_ && !busy) {
    ESP_LOGI(TAG, "Action finished: %s (height %.1f cm)", result_to_string(this->core_.last_result()),
             height / 10.0f);
  }
  this->was_busy_ = busy;
  if (this->status_sensor_ != nullptr && !busy && this->core_.last_result() != this->published_result_) {
    this->published_result_ = this->core_.last_result();
    this->status_sensor_->publish_state(result_to_string(this->published_result_));
  }
}

int AlzaET1Component::direction() const { return this->core_.direction(millis()); }

void AlzaET1Component::move_to_cm(float cm) {
  if (std::isnan(cm))
    return;
  ESP_LOGI(TAG, "Move to %.1f cm", cm);
  if (!this->core_.move_to((int) lroundf(cm * 10.0f), millis())) {
    ESP_LOGW(TAG, "Height is not known yet. Press any button on the desk panel once, then try again.");
    this->published_result_ = Result::NONE;  // force republish of the status
  }
}
void AlzaET1Component::hold_up() { this->core_.hold(CMD_UP, millis()); }
void AlzaET1Component::hold_down() { this->core_.hold(CMD_DOWN, millis()); }
void AlzaET1Component::stop() { this->core_.stop(millis()); }
void AlzaET1Component::press_memory(int number) {
  static const Command CMDS[] = {CMD_M1, CMD_M2, CMD_M3};
  if (number < 1 || number > 3) {
    ESP_LOGW(TAG, "Memory %d does not exist", number);
    return;
  }
  ESP_LOGI(TAG, "Press memory %d", number);
  this->core_.tap(CMDS[number - 1], 300, millis());
}
void AlzaET1Component::press_m() { this->core_.tap(CMD_M, 300, millis()); }
void AlzaET1Component::press_t() { this->core_.tap(CMD_T, 300, millis()); }
void AlzaET1Component::press_raw(uint8_t command, uint32_t duration_ms) {
  this->core_.tap((Command) command, duration_ms, millis());
}

// ------------------------------------------------------------------ cover

cover::CoverTraits AlzaET1Cover::get_traits() {
  auto traits = cover::CoverTraits();
  traits.set_supports_position(true);
  traits.set_supports_stop(true);
  traits.set_is_assumed_state(false);
  return traits;
}

void AlzaET1Cover::dump_config() {
  LOG_COVER("", "AlzaErgo ET1 Cover", this);
  ESP_LOGCONFIG(TAG, "  Height range: %.1f - %.1f cm", this->min_cm_, this->max_cm_);
}

void AlzaET1Cover::control(const cover::CoverCall &call) {
  if (call.get_stop()) {
    this->parent_->stop();
    return;
  }
  if (call.get_position().has_value()) {
    float pos = clamp(*call.get_position(), 0.0f, 1.0f);
    this->parent_->move_to_cm(this->min_cm_ + pos * (this->max_cm_ - this->min_cm_));
  }
}

void AlzaET1Cover::loop() {
  if (!this->parent_->has_height())
    return;
  float pos = (this->parent_->height_cm() - this->min_cm_) / (this->max_cm_ - this->min_cm_);
  pos = clamp(pos, 0.0f, 1.0f);
  const int dir = this->parent_->direction();
  if (pos == this->last_position_ && dir == this->last_direction_)
    return;
  this->last_position_ = pos;
  this->last_direction_ = dir;
  this->position = pos;
  this->current_operation = dir > 0   ? cover::COVER_OPERATION_OPENING
                            : dir < 0 ? cover::COVER_OPERATION_CLOSING
                                      : cover::COVER_OPERATION_IDLE;
  this->publish_state();
}

}  // namespace alza_et1
}  // namespace esphome
