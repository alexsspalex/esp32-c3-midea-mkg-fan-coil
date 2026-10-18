#include "midea_mkg_climate.h"

#include <cctype>
#include <cmath>
#include <cstdlib>

#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome::midea_mkg {

static const char *const TAG = "midea_mkg";

// XYE ids and timing (ms after sending a frame, then waiting for the reply)
static const uint8_t MASTER_ID = 0;
static const uint8_t SLAVE_ID = 0;
static const uint8_t MASTER_SEND_TIME = 140;
static const uint8_t SLAVE_TIMEOUT_TIME = 250;

static const char *const MODE_NAMES[] = {"Off", "Auto", "Auto_Heat", "Auto_Cool", "Cool",
                                         "Dry", "Heat", "Fan",       "Unknown"};

static climate::ClimateMode climate_mode(MideaACOpModeType mode) {
  switch (mode) {
    case MIDEA_AC_OPMODE_COOL:
      return climate::CLIMATE_MODE_COOL;
    case MIDEA_AC_OPMODE_HEAT:
      return climate::CLIMATE_MODE_HEAT;
    case MIDEA_AC_OPMODE_FAN:
      return climate::CLIMATE_MODE_FAN_ONLY;
    case MIDEA_AC_OPMODE_DRY:
      return climate::CLIMATE_MODE_DRY;
    case MIDEA_AC_OPMODE_AUTO:
    case MIDEA_AC_OPMODE_AUTO_HEAT:
    case MIDEA_AC_OPMODE_AUTO_COOL:
      return climate::CLIMATE_MODE_HEAT_COOL;
    default:
      return climate::CLIMATE_MODE_OFF;
  }
}

static MideaACOpModeType unit_mode(climate::ClimateMode mode) {
  switch (mode) {
    case climate::CLIMATE_MODE_COOL:
      return MIDEA_AC_OPMODE_COOL;
    case climate::CLIMATE_MODE_HEAT:
      return MIDEA_AC_OPMODE_HEAT;
    case climate::CLIMATE_MODE_FAN_ONLY:
      return MIDEA_AC_OPMODE_FAN;
    case climate::CLIMATE_MODE_DRY:
      return MIDEA_AC_OPMODE_DRY;
    default:
      return MIDEA_AC_OPMODE_OFF;
  }
}

static climate::ClimateFanMode climate_fan_mode(MideaACFanModeType fan) {
  switch (fan) {
    case MIDEA_AC_FANMODE_HIGH:
      return climate::CLIMATE_FAN_HIGH;
    case MIDEA_AC_FANMODE_MEDIUM:
      return climate::CLIMATE_FAN_MEDIUM;
    case MIDEA_AC_FANMODE_LOW:
      return climate::CLIMATE_FAN_LOW;
    default:
      return climate::CLIMATE_FAN_AUTO;
  }
}

static MideaACFanModeType unit_fan_mode(climate::ClimateFanMode fan) {
  switch (fan) {
    case climate::CLIMATE_FAN_HIGH:
      return MIDEA_AC_FANMODE_HIGH;
    case climate::CLIMATE_FAN_MEDIUM:
      return MIDEA_AC_FANMODE_MEDIUM;
    case climate::CLIMATE_FAN_LOW:
      return MIDEA_AC_FANMODE_LOW;
    default:
      return MIDEA_AC_FANMODE_AUTO;
  }
}

void MideaMkgClimate::setup() {
  // begin() queries the unit once
  this->xye_.begin(this, MASTER_ID, SLAVE_ID, MASTER_SEND_TIME, SLAVE_TIMEOUT_TIME);
  this->publish_unit_state_();
  this->publish_sensors_();
}

void MideaMkgClimate::update() {
  this->xye_.Update();
  this->log_frames_();
  this->publish_unit_state_();
  this->publish_sensors_();
}

void MideaMkgClimate::dump_config() {
  LOG_CLIMATE("", "Midea MKG fan coil", this);
  LOG_UPDATE_INTERVAL(this);
  LOG_SENSOR("  ", "In Air Temperature", this->in_air_temperature_sensor_);
  LOG_SENSOR("  ", "Coil A Temperature", this->coil_a_temperature_sensor_);
  LOG_SENSOR("  ", "Com State", this->com_state_sensor_);
}

climate::ClimateTraits MideaMkgClimate::traits() {
  auto traits = climate::ClimateTraits();
  traits.add_feature_flags(climate::CLIMATE_SUPPORTS_CURRENT_TEMPERATURE);
  // no Auto: not used on these fan coils. A unit put into Auto by its remote shows as heat_cool.
  traits.set_supported_modes({climate::CLIMATE_MODE_OFF, climate::CLIMATE_MODE_COOL, climate::CLIMATE_MODE_HEAT,
                              climate::CLIMATE_MODE_FAN_ONLY, climate::CLIMATE_MODE_DRY});
  traits.set_supported_fan_modes(
      {climate::CLIMATE_FAN_AUTO, climate::CLIMATE_FAN_LOW, climate::CLIMATE_FAN_MEDIUM, climate::CLIMATE_FAN_HIGH});
  // No louver positions: the MKG-250B ignores the position codes 0x41..0x45 (its remote
  // only has swing on/stop), and the MKG-300B takes no louver codes at all.
  traits.set_supported_swing_modes({climate::CLIMATE_SWING_OFF, climate::CLIMATE_SWING_VERTICAL});
  traits.set_visual_min_temperature(17);
  traits.set_visual_max_temperature(32);
  traits.set_visual_temperature_step(1);
  return traits;
}

void MideaMkgClimate::control(const climate::ClimateCall &call) {
  MideaACOpModeType mode = this->unit_mode_;
  if (call.get_mode().has_value()) {
    mode = unit_mode(*call.get_mode());
  }
  MideaACFanModeType fan = this->unit_fan_;
  if (call.get_fan_mode().has_value()) {
    fan = unit_fan_mode(*call.get_fan_mode());
  }
  float temp = this->target_temperature;
  if (call.get_target_temperature().has_value()) {
    temp = std::min(32.0f, std::max(17.0f, roundf(*call.get_target_temperature())));
  }
  if (std::isnan(temp)) {
    // no reply from the unit yet
    temp = 18;
  }
  bool swing = (this->swing_mode != climate::CLIMATE_SWING_OFF);
  if (call.get_swing_mode().has_value()) {
    swing = (*call.get_swing_mode() != climate::CLIMATE_SWING_OFF);
  }

  bool mode_changed = (mode != this->unit_mode_);
  bool swing_changed = (swing != (this->swing_mode != climate::CLIMATE_SWING_OFF));
  if (!mode_changed && !swing_changed && (fan == this->unit_fan_) && (temp == this->target_temperature)) {
    return;
  }

  // show the change right away; the re-poll after the set command corrects it
  this->unit_mode_ = mode;
  this->unit_fan_ = fan;
  if (mode != MIDEA_AC_OPMODE_UNKOWN) {
    this->mode = climate_mode(mode);
  }
  if (fan != MIDEA_AC_FANMODE_UNKNOWN) {
    this->fan_mode = climate_fan_mode(fan);
  }
  this->target_temperature = temp;
  this->swing_mode = swing ? climate::CLIMATE_SWING_VERTICAL : climate::CLIMATE_SWING_OFF;
  this->publish_state();

  if (swing_changed) {
    this->xye_.SwingChange = true;
  }
  this->send_set_(mode, fan, (uint8_t) temp, swing, mode_changed);
}

void MideaMkgClimate::send_set_(MideaACOpModeType mode, MideaACFanModeType fan, uint8_t temp, bool swing,
                                bool mode_requested) {
  // HA's mode can be stale (e.g. the unit was powered on by IR since the last poll),
  // so for temp/fan/swing changes query the unit and keep the mode it is actually in.
  // Not within 5 s of a mode command: the unit may not have applied it yet.
  if (mode_requested) {
    this->mode_cmd_ms_ = millis();
  } else if (millis() - this->mode_cmd_ms_ > 5000) {
    this->xye_.Update();
    if ((this->xye_.State.ACNotResponding == 0) && (this->xye_.State.OpMode != MIDEA_AC_OPMODE_UNKOWN)) {
      mode = this->xye_.State.OpMode;
      ESP_LOGD(TAG, "Keeping actual unit mode %s", MODE_NAMES[mode]);
    }
  }

  if (mode != MIDEA_AC_OPMODE_UNKOWN) {
    this->xye_.SetMode(mode);
  }
  if (mode == MIDEA_AC_OPMODE_OFF) {
    swing = false;
  }
  if (fan != MIDEA_AC_FANMODE_UNKNOWN) {
    this->xye_.SetFanMode(fan);
  }
  this->xye_.SetTemp(temp);
  // No SetSwingPos here: sending the position codes (0x41..0x47) in the mode-flags
  // byte made the MKG-300B drop to Off. The MKG-250B swing codes are handled in Update().
  this->xye_.SetSwing(swing ? MIDEA_SWING_ON : MIDEA_SWING_OFF);
  this->xye_.Update();
  this->log_frames_();
  this->publish_sensors_();

  // Some units (MKG-250B) answer a set with their state from BEFORE the command;
  // publishing that bounces HA back to the old values. Re-poll shortly instead.
  this->set_timeout("post_set_poll", 1500, [this]() { this->update(); });
}

void MideaMkgClimate::publish_unit_state_() {
  const MideaACPropertiesType &state = this->xye_.State;
  if (state.ACNotResponding != 0) {
    return;
  }
  bool changed = false;
  // track the actual unit state, so that re-requesting a setting that differs from
  // reality (e.g. after the unit refused a command) sends a new command
  this->unit_mode_ = state.OpMode;
  if (state.OpMode != MIDEA_AC_OPMODE_UNKOWN) {
    climate::ClimateMode mode = climate_mode(state.OpMode);
    changed |= (mode != this->mode);
    this->mode = mode;
  }
  this->unit_fan_ = state.FanMode;
  if (state.FanMode != MIDEA_AC_FANMODE_UNKNOWN) {
    climate::ClimateFanMode fan = climate_fan_mode(state.FanMode);
    changed |= (!this->fan_mode.has_value() || (*this->fan_mode != fan));
    this->fan_mode = fan;
  }
  float temp = (state.SetTemp > 0) ? state.SetTemp : 18;
  changed |= (temp != this->target_temperature);
  this->target_temperature = temp;
  // swing is reported in mode flags bit 0x04 (OperatingFlags carries water pump/lock bits)
  climate::ClimateSwingMode swing =
      (state.ModeFlags & 0x04) ? climate::CLIMATE_SWING_VERTICAL : climate::CLIMATE_SWING_OFF;
  changed |= (swing != this->swing_mode);
  this->swing_mode = swing;
  float current = state.T1Temp;
  changed |= (current != this->current_temperature);
  this->current_temperature = current;
  if (changed) {
    this->publish_state();
  }
}

void MideaMkgClimate::publish_sensors_() {
  const MideaACPropertiesType &state = this->xye_.State;
  // temperatures only from a valid reply; State keeps the last parsed values
  if (state.ACNotResponding == 0) {
    if (this->in_air_temperature_sensor_ != nullptr) {
      this->in_air_temperature_sensor_->publish_state(state.T1Temp);
    }
    if (this->coil_a_temperature_sensor_ != nullptr) {
      this->coil_a_temperature_sensor_->publish_state(state.T2ATemp);
    }
  }
  if (this->com_state_sensor_ != nullptr) {
    this->com_state_sensor_->publish_state(state.ACNotResponding);
  }
}

void MideaMkgClimate::log_frames_() {
  char buf[format_hex_pretty_size(32)];
  ESP_LOGD(TAG, "Sent: %s", format_hex_pretty_to(buf, this->xye_.SentData, 16, ' '));
  ESP_LOGD(TAG, "Recv: %s", format_hex_pretty_to(buf, this->xye_.ReceivedData, 32, ' '));
}

void MideaMkgClimate::send_raw(const std::string &frame) {
  uint8_t buf[16] = {0};
  size_t n = 0;
  std::string hex;
  for (char c : frame) {
    if (isxdigit((unsigned char) c)) {
      hex += c;
    }
  }
  for (size_t i = 0; i + 1 < hex.size() && n < 16; i += 2) {
    buf[n++] = strtoul(hex.substr(i, 2).c_str(), nullptr, 16);
  }
  this->xye_.SendRaw(buf);

  char sent[format_hex_pretty_size(16)];
  char recv[format_hex_pretty_size(32)];
  ESP_LOGI(TAG, "Sent: %s", format_hex_pretty_to(sent, this->xye_.SentData, 16, ' '));
  ESP_LOGI(TAG, "Recv: %s (com state %d)", format_hex_pretty_to(recv, this->xye_.ReceivedData, 32, ' '),
           this->xye_.State.ACNotResponding);
}

}  // namespace esphome::midea_mkg
