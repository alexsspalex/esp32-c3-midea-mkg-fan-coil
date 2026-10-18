#include "esphome.h"



#define DF2_DI_PIN 13   //TX GPIO1
#define DF2_RO_PIN 13   //RX  GPIO3
#define DF2_SERIAL_COM_MASTER_SEND_TIME 140
#define DF2_SERIAL_COM_SLAVE_TIMEOUT_TIME 250
#include <esp32_midea_RS485.h>


#define DF2_SERIAL_COM_BUS &Serial1
#define DF2_SERIAL_COM_MASTER_ID 0
#define DF2_SERIAL_COM_SLAVE_ID 0

#define NOP() asm volatile ("nop")
//float DesiredTemp2=18;

class BunicutzACSensor2;
// the fan coil on this ESP; the climate entity sends its changes through it
static BunicutzACSensor2 *bunicutz_ac = nullptr;

class BunicutzACSensor2 : public PollingComponent, public Sensor {
 public:
  // constructor
  

  Sensor *ACT1Temp = new Sensor();
  Sensor *ACT2ATemp = new Sensor();
//   Sensor *ACT2BTemp = new Sensor();
//   Sensor *ACT3Temp = new Sensor();
  Sensor *ACNotResponding = new Sensor();
  std::string SetMode = "Unknown";
  std::string SetFanMode = "Unknown";
  uint8_t SetTemp = 18;
  //bool aux_heat = 0;
  //bool echo_sleep = 0;
  //bool vent = 0;
  bool swing = 0;
  //bool lock = 0;

  esphome::template_::TemplateSelect *_SetMode;
  esphome::template_::TemplateSelect *_SetFanMode;
  esphome::template_::TemplateNumber *_SetTemp;
  //esphome::template_::TemplateSwitch *_aux_heat;
  //esphome::template_::TemplateSwitch *_echo_sleep;
  //esphome::template_::TemplateSwitch *_vent;
  esphome::template_::TemplateSwitch *_swing;
  //esphome::template_::TemplateSwitch *_lock;

  uint8_t update_command=0;
  uint8_t update_internal=0;
  // set by the Mode select callback: only an explicit mode change may change the mode
  bool mode_requested = false;
  uint32_t mode_cmd_ms = 0;

  BunicutzACSensor2(\
  esphome::template_::TemplateSelect *&_SetMode_in,\
  esphome::template_::TemplateSelect *&_SetFanMode_in,\
  esphome::template_::TemplateNumber *&_SetTemp_in, \
  esphome::template_::TemplateSwitch *&_swing_in \
  ) : PollingComponent(5000)  {
  bunicutz_ac = this;
  _SetMode=_SetMode_in;
  _SetFanMode = _SetFanMode_in;
  _SetTemp=_SetTemp_in;
  _swing = _swing_in;

    _SetMode->add_on_state_callback([this](std::string value, size_t size)
                                        { if((1 != update_internal)&&(value != SetMode)){update_command =1; mode_requested = true; update2();} });
    _SetFanMode->add_on_state_callback([this](std::string value, size_t size)
                                        { if((1 != update_internal)&&(value != SetFanMode)){update_command =1;update2();}});
    _SetTemp->add_on_state_callback([this](float value)
                                        { if((1 != update_internal)&&(value != SetTemp)){update_command =1;update2();}});
    _swing->add_on_state_callback([this](bool value)
                                        { if((1 != update_internal)&&(value != swing)){update_command =1; ESP32_Midea_RS485.SwingChange = true; update2();}});
    // No louver position control: the MKG-250B ignores the position codes 0x41..0x45
    // (its remote only has swing on/stop), and the MKG-300B takes no louver codes at all.

  }

  float get_setup_priority() const override { return esphome::setup_priority::AFTER_WIFI; }

  void setup() override {
    
    ESP32_Midea_RS485.begin(DF2_SERIAL_COM_BUS,DF2_RO_PIN,DF2_DI_PIN,DF2_SERIAL_COM_MASTER_ID,DF2_SERIAL_COM_SLAVE_ID,
    DF2_SERIAL_COM_MASTER_SEND_TIME,DF2_SERIAL_COM_SLAVE_TIMEOUT_TIME);

  }

  void update2()  {
    ESP_LOGD("custom","Force update ");
    update();
  }

  // Apply several changes with one set command. A climate call can change mode, temp,
  // fan and swing at once; going through the entity callbacks would send one frame per
  // change, and the unit beeps on every frame.
  void apply(const std::string &mode, const std::string &fan, float temp, bool new_swing)
  {
    bool mode_changed = (mode != _SetMode->state);
    bool swing_changed = (new_swing != _swing->state);
    if(!mode_changed && !swing_changed && (fan == _SetFanMode->state) && (temp == _SetTemp->state))
    {
        return;
    }
    // update the HA entities without their callbacks sending a command each
    update_internal = 1;
    if(mode_changed) { _SetMode->publish_state(mode); }
    if(fan != _SetFanMode->state) { _SetFanMode->publish_state(fan); }
    if(temp != _SetTemp->state) { _SetTemp->publish_state(temp); }
    if(swing_changed) { _swing->publish_state(new_swing); }
    update_internal = 0;

    mode_requested = mode_changed;
    if(swing_changed) { ESP32_Midea_RS485.SwingChange = true; }
    update_command = 1;
    update2();
  }

  int64_t lasttime = 0;
  int64_t started = 0;
  
  void update() override {  
    struct timeval tv;
	gettimeofday(&tv, NULL);
	int64_t ctime = (tv.tv_sec * 1000LL + (tv.tv_usec / 1000LL));

    ESP_LOGD("custom","update time 2 : %u ",ctime);
    if (started == 0 || ctime-lasttime > 4000) {
        lasttime = ctime;
        started = 1;
        updateExecute();
    } else {    
        ESP_LOGD("custom","Delay execution");
        uint32_t m = micros();
        uint32_t e = (m + 4000);
        if(m > e){ //overflow
            while(micros() > e){
                NOP();
            }
        }
        while(micros() < e){
            NOP();
        }
        ESP_LOGD("custom","Continue execution");
        // no "update_command = 1" here: that turned any poll within 4 s of a command
        // into a set command built from HA's (possibly stale) state
        started = 1;
        updateExecute();
    }
    started = 0;
    
    }

  void updateExecute()  {
  float temp;
  uint8_t index;
  bool sent_set = false;

  if(1==update_command)
  {
    SetMode = _SetMode->state.c_str();
    swing = _swing->state;
    SetFanMode = _SetFanMode->state.c_str();

    // HA's mode can be stale (e.g. the unit was powered on by IR since the last poll),
    // so for temp/fan/swing changes query the unit and keep the mode it is actually in.
    // Not within 5 s of a mode command: the unit may not have applied it yet.
    if(mode_requested)
    {
        mode_cmd_ms = millis();
    }
    else if(millis() - mode_cmd_ms > 5000)
    {
        static const char *const mode_names[] = {"Off","Auto","Auto_Heat","Auto_Cool","Cool","Dry","Heat","Fan","Unknown"};
        ESP32_Midea_RS485.Update();
        if((ESP32_Midea_RS485.State.ACNotResponding == 0) && (ESP32_Midea_RS485.State.OpMode != MIDEA_AC_OPMODE_UNKOWN))
        {
            SetMode = mode_names[ESP32_Midea_RS485.State.OpMode];
            ESP_LOGD("custom","Keeping actual unit mode %s", SetMode.c_str());
        }
    }
    mode_requested = false;

    if(SetMode == "Auto")
    {
        ESP32_Midea_RS485.SetMode(MIDEA_AC_OPMODE_AUTO);
    }
    if(SetMode == "Auto_Heat")
    {
        ESP32_Midea_RS485.SetMode(MIDEA_AC_OPMODE_AUTO_HEAT);
    }
    if(SetMode == "Auto_Cool")
    {
        ESP32_Midea_RS485.SetMode(MIDEA_AC_OPMODE_AUTO_COOL);
    }
    if(SetMode == "Off")
    {
        ESP32_Midea_RS485.SetMode(MIDEA_AC_OPMODE_OFF);
        swing=false;
    }
    if(SetMode =="Cool")
    {
        ESP32_Midea_RS485.SetMode(MIDEA_AC_OPMODE_COOL);
    }
    if(SetMode == "Heat")
    {
        ESP32_Midea_RS485.SetMode(MIDEA_AC_OPMODE_HEAT);
    }
    if(SetMode == "Dry")
    {
        ESP32_Midea_RS485.SetMode(MIDEA_AC_OPMODE_DRY);
    }
    if(SetMode == "Fan")
    {
        ESP32_Midea_RS485.SetMode(MIDEA_AC_OPMODE_FAN);
    }



    if(SetFanMode=="Auto")
    {
        ESP32_Midea_RS485.SetFanMode(MIDEA_AC_FANMODE_AUTO);
    }
    if(SetFanMode=="High")
    {
        ESP32_Midea_RS485.SetFanMode(MIDEA_AC_FANMODE_HIGH);
    }
    if(SetFanMode=="Medium")
    {
        ESP32_Midea_RS485.SetFanMode(MIDEA_AC_FANMODE_MEDIUM);
    }
    if(SetFanMode=="Low")
    {
        ESP32_Midea_RS485.SetFanMode(MIDEA_AC_FANMODE_LOW);
    }
    
    SetTemp = (_SetTemp->state)/1;
    ESP32_Midea_RS485.SetTemp(SetTemp);

    // aux_heat = _aux_heat->state;
    // if(!aux_heat)
    // {
    //     ESP32_Midea_RS485.SetAuxHeat_Turbo(MIDEA_AC_ACTIVE);
    // }else
    //     {
    //         ESP32_Midea_RS485.SetAuxHeat_Turbo(MIDEA_AC_INACTIVE);
    //     }
    
    // echo_sleep = _echo_sleep->state;
    // if(!echo_sleep)
    // {
    //     ESP32_Midea_RS485.SetEcho_Sleep(MIDEA_AC_ACTIVE);
    // }else
    //     {
    //         ESP32_Midea_RS485.SetEcho_Sleep(MIDEA_AC_INACTIVE);
    //     }

    // vent = _vent->state;
    // if(!vent)
    // {
    //     ESP32_Midea_RS485.SetVent(MIDEA_AC_ACTIVE);
    // }else
    //     {
    //         ESP32_Midea_RS485.SetVent(MIDEA_AC_INACTIVE);
    //     }


    if(swing)
    {
        ESP32_Midea_RS485.SetSwing(MIDEA_SWING_ON);

  
  
    }else
    {
        ESP32_Midea_RS485.SetSwing(MIDEA_SWING_OFF);
    }


    // No SetSwingPos here: sending the position codes (0x41..0x47) in the mode-flags
    // byte made the MKG-300B drop to Off. The MKG-250B swing codes are handled in Update().


    update_command = 0;
    sent_set = true;
  }

  ESP32_Midea_RS485.Update();

  ESP_LOGD("custom","SentData: %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x ",\
  ESP32_Midea_RS485.SentData[0],\
  ESP32_Midea_RS485.SentData[1],\
  ESP32_Midea_RS485.SentData[2],\
  ESP32_Midea_RS485.SentData[3],\
  ESP32_Midea_RS485.SentData[4],\
  ESP32_Midea_RS485.SentData[5],\
  ESP32_Midea_RS485.SentData[6],\
  ESP32_Midea_RS485.SentData[7],\
  ESP32_Midea_RS485.SentData[8],\
  ESP32_Midea_RS485.SentData[9],\
  ESP32_Midea_RS485.SentData[10],\
  ESP32_Midea_RS485.SentData[11],\
  ESP32_Midea_RS485.SentData[12],\
  ESP32_Midea_RS485.SentData[13],\
  ESP32_Midea_RS485.SentData[14],\
  ESP32_Midea_RS485.SentData[15]);
  ESP_LOGD("custom","ReceivedData: %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x",\
  ESP32_Midea_RS485.ReceivedData[0],\
  ESP32_Midea_RS485.ReceivedData[1],\
  ESP32_Midea_RS485.ReceivedData[2],\
  ESP32_Midea_RS485.ReceivedData[3],\
  ESP32_Midea_RS485.ReceivedData[4],\
  ESP32_Midea_RS485.ReceivedData[5],\
  ESP32_Midea_RS485.ReceivedData[6],\
  ESP32_Midea_RS485.ReceivedData[7],\
  ESP32_Midea_RS485.ReceivedData[8],\
  ESP32_Midea_RS485.ReceivedData[9],\
  ESP32_Midea_RS485.ReceivedData[10],\
  ESP32_Midea_RS485.ReceivedData[11],\
  ESP32_Midea_RS485.ReceivedData[12],\
  ESP32_Midea_RS485.ReceivedData[13],\
  ESP32_Midea_RS485.ReceivedData[14],\
  ESP32_Midea_RS485.ReceivedData[15],\
  ESP32_Midea_RS485.ReceivedData[16],\
  ESP32_Midea_RS485.ReceivedData[17],\
  ESP32_Midea_RS485.ReceivedData[18],\
  ESP32_Midea_RS485.ReceivedData[19],\
  ESP32_Midea_RS485.ReceivedData[20],\
  ESP32_Midea_RS485.ReceivedData[21],\
  ESP32_Midea_RS485.ReceivedData[22],\
  ESP32_Midea_RS485.ReceivedData[23],\
  ESP32_Midea_RS485.ReceivedData[24],\
  ESP32_Midea_RS485.ReceivedData[25],\
  ESP32_Midea_RS485.ReceivedData[26],\
  ESP32_Midea_RS485.ReceivedData[27],\
  ESP32_Midea_RS485.ReceivedData[28],\
  ESP32_Midea_RS485.ReceivedData[29],\
  ESP32_Midea_RS485.ReceivedData[30],\
  ESP32_Midea_RS485.ReceivedData[31],\
  ESP32_Midea_RS485.ReceivedData[32],\
  ESP32_Midea_RS485.ReceivedData[33],\
  ESP32_Midea_RS485.ReceivedData[34],\
  ESP32_Midea_RS485.ReceivedData[35],\
  ESP32_Midea_RS485.ReceivedData[36],\
  ESP32_Midea_RS485.ReceivedData[37],\
  ESP32_Midea_RS485.ReceivedData[38],\
  ESP32_Midea_RS485.ReceivedData[39]);
  
  for(index=0;index<40;index++)
  {
    ESP32_Midea_RS485.ReceivedData[index]=0;
  }
  
  if(sent_set)
  {
    // Some units (MKG-250B) answer a set with their state from BEFORE the command;
    // publishing that bounces HA back to the old values. Re-poll shortly instead.
    this->set_timeout("post_set_poll", 1500, [this]() { this->update(); });
  }
  else if(ESP32_Midea_RS485.State.ACNotResponding == 0)
  {
    update_internal = 1;
    
    //ESP_LOGD("custom","---- TimerStart: %x ",\
       ESP32_Midea_RS485.State.TimerStart);
    //ESP_LOGD("custom","---- TimerStop: %x ",\
       ESP32_Midea_RS485.State.TimerStop);

    if(ESP32_Midea_RS485.State.OpMode == MIDEA_AC_OPMODE_AUTO)
    {
       _SetMode->publish_state("Auto");
    } else if(ESP32_Midea_RS485.State.OpMode == MIDEA_AC_OPMODE_AUTO_COOL)
    {
       _SetMode->publish_state("Auto_Cool");
    }  else if(ESP32_Midea_RS485.State.OpMode == MIDEA_AC_OPMODE_AUTO_HEAT)
    {
       _SetMode->publish_state("Auto_Heat");
    }   else if(ESP32_Midea_RS485.State.OpMode == MIDEA_AC_OPMODE_OFF)
    {
        _SetMode->publish_state("Off");
    }else if(ESP32_Midea_RS485.State.OpMode ==MIDEA_AC_OPMODE_COOL)
    {
        _SetMode->publish_state("Cool");
    }else if(ESP32_Midea_RS485.State.OpMode == MIDEA_AC_OPMODE_HEAT)
    {
        _SetMode->publish_state("Heat");
    }else if(ESP32_Midea_RS485.State.OpMode == MIDEA_AC_OPMODE_DRY)
    {
        _SetMode->publish_state("Dry");
    }else if(ESP32_Midea_RS485.State.OpMode == MIDEA_AC_OPMODE_FAN)
    {
        _SetMode->publish_state("Fan");
    }else
    {
        _SetMode->publish_state("Unknown");
    }
    // track the actual unit state, so that re-selecting an option that differs
    // from reality (e.g. after the unit refused a command) sends a new command
    SetMode = _SetMode->state;

    if(ESP32_Midea_RS485.State.FanMode == MIDEA_AC_FANMODE_AUTO)
    {
       _SetFanMode->publish_state("Auto");
    }else if(ESP32_Midea_RS485.State.FanMode == MIDEA_AC_FANMODE_HIGH)
    {
        _SetFanMode->publish_state("High");
    }else if(ESP32_Midea_RS485.State.FanMode ==MIDEA_AC_FANMODE_MEDIUM)
    {
        _SetFanMode->publish_state("Medium");
    }else if(ESP32_Midea_RS485.State.FanMode == MIDEA_AC_FANMODE_LOW)
    {
        _SetFanMode->publish_state("Low");
    }else
    {
        _SetFanMode->publish_state("Unknown");
    }
    SetFanMode = _SetFanMode->state;

    if(ESP32_Midea_RS485.State.SetTemp>0)
    {
        temp = ESP32_Midea_RS485.State.SetTemp * 1.0;
        _SetTemp->publish_state(temp);
    }else
        {
            _SetTemp->publish_state(18);
        }
    SetTemp = (uint8_t)_SetTemp->state;
    
    //_aux_heat->publish_state((ESP32_Midea_RS485.State.OperatingFlags&0x02)>0);
    //_echo_sleep->publish_state((ESP32_Midea_RS485.State.OperatingFlags&0x01)>0);
    //_vent->publish_state((ESP32_Midea_RS485.State.OperatingFlags&0x88)>0);
    //ESP_LOGD("custom","OperatingFlags: %x ",\
    ESP32_Midea_RS485.State.OperatingFlags);
    //_swing->publish_state((ESP32_Midea_RS485.State.OperatingFlags&0x05)==1);
    // swing is reported in mode flags bit 0x04 (OperatingFlags carries water pump/lock bits)
    _swing->publish_state((ESP32_Midea_RS485.State.ModeFlags & 0x04) != 0);
    swing = _swing->state;
    

    update_internal = 0;
  } 

  ACT1Temp->publish_state(ESP32_Midea_RS485.State.T1Temp);
  ACT2ATemp->publish_state(ESP32_Midea_RS485.State.T2ATemp);
  //ACT2BTemp->publish_state(ESP32_Midea_RS485.State.T2BTemp);
  //ACT3Temp->publish_state(ESP32_Midea_RS485.State.T3Temp);
  ACNotResponding->publish_state(ESP32_Midea_RS485.State.ACNotResponding);

  }
};

// One HA climate entity for the fan coil. It mirrors the Mode / Fan Mode / Set Temp / Swing
// entities, which BunicutzACSensor2 keeps in sync with the unit, and sends changes through
// BunicutzACSensor2::apply(), so each climate call is one set command.
class MideaFanCoilClimate : public esphome::Component, public esphome::climate::Climate {
 public:
  MideaFanCoilClimate(esphome::select::Select *mode, esphome::select::Select *fan_mode,
                      esphome::number::Number *set_temp, esphome::switch_::Switch *swing,
                      esphome::sensor::Sensor *current_temp)
      : mode_(mode), fan_mode_(fan_mode), set_temp_(set_temp), swing_(swing), current_temp_(current_temp) {}

  void setup() override {
    mode_->add_on_state_callback([this](std::string value, size_t index) { this->schedule_publish_(); });
    fan_mode_->add_on_state_callback([this](std::string value, size_t index) { this->schedule_publish_(); });
    set_temp_->add_on_state_callback([this](float value) { this->schedule_publish_(); });
    swing_->add_on_state_callback([this](bool value) { this->schedule_publish_(); });
    current_temp_->add_on_state_callback([this](float value) { this->schedule_publish_(); });
  }

  esphome::climate::ClimateTraits traits() override {
    using namespace esphome::climate;
    auto traits = ClimateTraits();
    traits.set_supports_current_temperature(true);
    // no Auto: not used on these fan coils. A unit put into Auto by its remote still
    // shows as Heat/Cool (see mode_from_option_).
    traits.set_supported_modes({CLIMATE_MODE_OFF, CLIMATE_MODE_COOL, CLIMATE_MODE_HEAT, CLIMATE_MODE_FAN_ONLY,
                                CLIMATE_MODE_DRY});
    traits.set_supported_fan_modes({CLIMATE_FAN_AUTO, CLIMATE_FAN_LOW, CLIMATE_FAN_MEDIUM, CLIMATE_FAN_HIGH});
    traits.set_supported_swing_modes({CLIMATE_SWING_OFF, CLIMATE_SWING_VERTICAL});
    traits.set_visual_min_temperature(17);
    traits.set_visual_max_temperature(32);
    traits.set_visual_temperature_step(1);
    return traits;
  }

  void control(const esphome::climate::ClimateCall &call) override {
    if (bunicutz_ac == nullptr) {
      return;
    }
    std::string mode = mode_->state;
    if (call.get_mode().has_value()) {
      mode = mode_option_(*call.get_mode());
    }
    std::string fan = fan_mode_->state;
    if (call.get_fan_mode().has_value()) {
      fan = fan_option_(*call.get_fan_mode());
    }
    float temp = set_temp_->state;
    if (call.get_target_temperature().has_value()) {
      temp = std::min(32.0f, std::max(17.0f, roundf(*call.get_target_temperature())));
    }
    bool swing = swing_->state;
    if (call.get_swing_mode().has_value()) {
      swing = (*call.get_swing_mode() != esphome::climate::CLIMATE_SWING_OFF);
    }
    bunicutz_ac->apply(mode, fan, temp, swing);
  }

 protected:
  esphome::select::Select *mode_;
  esphome::select::Select *fan_mode_;
  esphome::number::Number *set_temp_;
  esphome::switch_::Switch *swing_;
  esphome::sensor::Sensor *current_temp_;

  // a poll updates several entities in a row; publish once, after the last of them
  void schedule_publish_() {
    this->set_timeout("publish", 50, [this]() { this->publish_(); });
  }

  void publish_() {
    using namespace esphome::climate;
    bool changed = false;
    if (mode_->has_state() && (mode_->state != "Unknown")) {
      ClimateMode m = mode_from_option_(mode_->state);
      changed |= (m != this->mode);
      this->mode = m;
    }
    if (fan_mode_->has_state() && (fan_mode_->state != "Unknown")) {
      ClimateFanMode f = fan_from_option_(fan_mode_->state);
      changed |= (!this->fan_mode.has_value() || (*this->fan_mode != f));
      this->fan_mode = f;
    }
    if (set_temp_->has_state()) {
      changed |= (set_temp_->state != this->target_temperature);
      this->target_temperature = set_temp_->state;
    }
    ClimateSwingMode s = swing_->state ? CLIMATE_SWING_VERTICAL : CLIMATE_SWING_OFF;
    changed |= (s != this->swing_mode);
    this->swing_mode = s;
    if (current_temp_->has_state()) {
      changed |= (current_temp_->state != this->current_temperature);
      this->current_temperature = current_temp_->state;
    }
    if (changed) {
      this->publish_state();
    }
  }

  static esphome::climate::ClimateMode mode_from_option_(const std::string &option) {
    using namespace esphome::climate;
    if (option == "Cool") return CLIMATE_MODE_COOL;
    if (option == "Heat") return CLIMATE_MODE_HEAT;
    if (option == "Fan") return CLIMATE_MODE_FAN_ONLY;
    if (option == "Dry") return CLIMATE_MODE_DRY;
    if ((option == "Auto") || (option == "Auto_Heat") || (option == "Auto_Cool")) return CLIMATE_MODE_HEAT_COOL;
    return CLIMATE_MODE_OFF;
  }

  static std::string mode_option_(esphome::climate::ClimateMode mode) {
    using namespace esphome::climate;
    switch (mode) {
      case CLIMATE_MODE_COOL: return "Cool";
      case CLIMATE_MODE_HEAT: return "Heat";
      case CLIMATE_MODE_FAN_ONLY: return "Fan";
      case CLIMATE_MODE_DRY: return "Dry";
      default: return "Off";
    }
  }

  static esphome::climate::ClimateFanMode fan_from_option_(const std::string &option) {
    using namespace esphome::climate;
    if (option == "High") return CLIMATE_FAN_HIGH;
    if (option == "Medium") return CLIMATE_FAN_MEDIUM;
    if (option == "Low") return CLIMATE_FAN_LOW;
    return CLIMATE_FAN_AUTO;
  }

  static std::string fan_option_(esphome::climate::ClimateFanMode fan) {
    using namespace esphome::climate;
    switch (fan) {
      case CLIMATE_FAN_HIGH: return "High";
      case CLIMATE_FAN_MEDIUM: return "Medium";
      case CLIMATE_FAN_LOW: return "Low";
      default: return "Auto";
    }
  }
};
