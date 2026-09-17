#pragma once

#include "esphome/components/i2c/i2c.h"
#include "esphome/components/touchscreen/touchscreen.h"
#include "esphome/core/component.h"
#include "esphome/core/hal.h"

namespace esphome::cst3530 {

// Der CST3530 arbeitet NICHT mit 16-Bit-Registeradressen wie CST328/GT911, sondern mit
// 32-Bit-Befehlswoertern (MSB zuerst, 4 Bytes). Werte 1:1 aus Waveshares
// esp_lcd_touch_cst3530.c bzw. SensorLib TouchDrvCST3530.
static const uint32_t CST3530_CMD_READ = 0xD0070000;
static const uint32_t CST3530_CMD_INFO = 0xD0030000;
static const uint32_t CST3530_CMD_CLEAR = 0xD00002AB;

static const uint8_t CST3530_MAX_POINTS = 5;
static const uint8_t CST3530_READ_SIZE = 32;
static const uint8_t CST3530_INFO_SIZE = 50;
static const uint8_t CST3530_SETUP_ATTEMPTS = 5;

class CST3530Touchscreen : public touchscreen::Touchscreen, public i2c::I2CDevice {
 public:
  void setup() override;
  void dump_config() override;

  void set_interrupt_pin(InternalGPIOPin *pin) { this->interrupt_pin_ = pin; }
  void set_reset_pin(GPIOPin *pin) { this->reset_pin_ = pin; }

 protected:
  void update_touches() override;
  void continue_setup_();
  i2c::ErrorCode command_(uint32_t cmd, uint8_t *read_data = nullptr, size_t read_len = 0);

  InternalGPIOPin *interrupt_pin_{};
  GPIOPin *reset_pin_{};

  uint32_t chip_id_{};
  uint32_t project_id_{};
  uint32_t fw_version_{};
  uint16_t res_x_{};
  uint16_t res_y_{};
  uint8_t key_count_{};
  uint8_t setup_attempts_{};
  bool setup_complete_{};
};

}  // namespace esphome::cst3530
