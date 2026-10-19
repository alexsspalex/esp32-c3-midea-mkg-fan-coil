#pragma once

#include <string>

#include "esphome/components/climate/climate.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "esp32_midea_RS485.h"

namespace esphome::midea_mkg {

// One Midea MKG fan coil on the XYE (RS485) bus. Polls the unit every update_interval and
// sends each climate call as one set command (the unit beeps on every frame).
class MideaMkgClimate : public climate::Climate, public PollingComponent, public uart::UARTDevice {
 public:
  void set_in_air_temperature_sensor(sensor::Sensor *sensor) { this->in_air_temperature_sensor_ = sensor; }
  void set_coil_a_temperature_sensor(sensor::Sensor *sensor) { this->coil_a_temperature_sensor_ = sensor; }
  void set_com_state_sensor(sensor::Sensor *sensor) { this->com_state_sensor_ = sensor; }

  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }
  void setup() override;
  void update() override;
  void dump_config() override;

  // Debug: send an arbitrary XYE frame, e.g. "aa c3 00 00 80 00 88 80 14 00 80 80 00".
  // Bytes 13 (command check), 14 (CRC) and 15 (prologue) are filled in automatically.
  void send_raw(const std::string &frame);

 protected:
  climate::ClimateTraits traits() override;
  void control(const climate::ClimateCall &call) override;

  void send_set_(MideaACOpModeType mode, MideaACFanModeType fan, uint8_t temp, bool swing, bool mode_requested);
  void publish_unit_state_();
  void publish_sensors_();
  void log_frames_();

  ESP32_Midea_RS485Class xye_;
  // the unit's mode and fan as last reported (or just requested). Kept as XYE values: the
  // Auto variants share one climate mode, and Unknown has none.
  MideaACOpModeType unit_mode_{MIDEA_AC_OPMODE_UNKOWN};
  MideaACFanModeType unit_fan_{MIDEA_AC_FANMODE_UNKNOWN};
  uint32_t mode_cmd_ms_{0};

  sensor::Sensor *in_air_temperature_sensor_{nullptr};
  sensor::Sensor *coil_a_temperature_sensor_{nullptr};
  sensor::Sensor *com_state_sensor_{nullptr};
};

}  // namespace esphome::midea_mkg
