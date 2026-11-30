#pragma once
#include "esphome/core/component.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/cover/cover.h"
#include "desk_core.h"

namespace esphome {
namespace alza_et1 {

class AlzaET1Component : public Component, public alza_et1_core::DeskIO {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_box_uart(uart::UARTComponent *uart) { this->box_ = uart; }
  void set_panel_uart(uart::UARTComponent *uart) { this->panel_ = uart; }
  void set_key_pin(GPIOPin *pin) { this->key_pin_ = pin; }
  void set_panel_key_pin(GPIOPin *pin) { this->panel_key_pin_ = pin; }
  void set_max_move_time(uint32_t ms) { this->core_.settings.max_move_ms = ms; }
  void set_height_sensor(sensor::Sensor *s) { this->height_sensor_ = s; }
  void set_display_sensor(text_sensor::TextSensor *s) { this->display_sensor_ = s; }
  void set_status_sensor(text_sensor::TextSensor *s) { this->status_sensor_ = s; }

  // ---- API for lambdas / automations ----
  /// Move to an absolute height in centimetres.
  void move_to_cm(float cm);
  /// Hold "up" until stop() is called (or max_move_time passes).
  void hold_up();
  void hold_down();
  void stop();
  /// Press memory button 1..3 (moves to the preset stored in the control box).
  void press_memory(int number);
  /// Short press of the M / T button.
  void press_m();
  void press_t();
  /// Low level: press any command byte for the given time.
  void press_raw(uint8_t command, uint32_t duration_ms);

  float height_cm() const { return this->core_.height_mm() / 10.0f; }
  bool has_height() const { return this->core_.height_mm() != 0; }
  int direction() const;
  bool busy() const { return this->core_.busy(); }
  bool locked() const { return this->core_.locked(); }

  void write_box(const uint8_t *data, size_t len) override;

 protected:
  uart::UARTComponent *box_{nullptr};
  uart::UARTComponent *panel_{nullptr};
  GPIOPin *key_pin_{nullptr};
  GPIOPin *panel_key_pin_{nullptr};
  sensor::Sensor *height_sensor_{nullptr};
  text_sensor::TextSensor *display_sensor_{nullptr};
  text_sensor::TextSensor *status_sensor_{nullptr};
  HighFrequencyLoopRequester high_freq_;
  alza_et1_core::DeskCore core_{this};

  bool key_state_{false};
  int published_height_{-1};
  std::string published_display_{"\x01"};
  uint32_t last_display_publish_{0};
  bool was_busy_{false};
  alza_et1_core::Result published_result_{alza_et1_core::Result::NONE};
};

class AlzaET1Cover : public cover::Cover, public Component {
 public:
  void set_parent(AlzaET1Component *parent) { this->parent_ = parent; }
  void set_min_height(float cm) { this->min_cm_ = cm; }
  void set_max_height(float cm) { this->max_cm_ = cm; }
  void loop() override;
  void dump_config() override;
  cover::CoverTraits get_traits() override;

 protected:
  void control(const cover::CoverCall &call) override;
  AlzaET1Component *parent_{nullptr};
  float min_cm_{62.0f};
  float max_cm_{128.0f};
  float last_position_{-1.0f};
  int last_direction_{2};
};

}  // namespace alza_et1
}  // namespace esphome
