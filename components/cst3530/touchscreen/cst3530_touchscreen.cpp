#include "cst3530_touchscreen.h"
#include "esphome/core/log.h"

#include <cinttypes>

// Portierung von Waveshares ESP-IDF-Treiber esp_lcd_touch_cst3530 (Waveshare-ESP32-components,
// display/touch/esp_lcd_touch_cst3530) auf die ESPHome-Touchscreen-Basisklasse.
// Hintergrund: Waveshare liefert das ESP32-S3-Touch-LCD-2.8 seit 05.06.2026 als V2 mit CST3530
// statt CST328 aus -- anderes Protokoll (32-Bit-Befehle statt 16-Bit-Register), Adresse 0x58.

namespace esphome::cst3530 {

static const char *const TAG = "cst3530.touchscreen";

static const uint32_t CST3530_RESET_LOW_MS = 30;   // SensorLib: rstHoldTimeMs
static const uint32_t CST3530_BOOT_WAIT_MS = 100;  // SensorLib 50 ms, Waveshare 10 ms + Retries
static const uint32_t CST3530_RETRY_MS = 20;

static uint16_t checksum16(uint16_t init, const uint8_t *buf, size_t len) {
  uint16_t sum = init;
  while (len--)
    sum += *buf++;
  return sum;
}

void CST3530Touchscreen::setup() {
  if (this->reset_pin_ == nullptr) {
    this->continue_setup_();
    return;
  }
  this->reset_pin_->setup();
  this->reset_pin_->digital_write(false);
  this->set_timeout(CST3530_RESET_LOW_MS, [this] {
    this->reset_pin_->digital_write(true);
    this->set_timeout(CST3530_BOOT_WAIT_MS, [this] { this->continue_setup_(); });
  });
}

void CST3530Touchscreen::continue_setup_() {
  uint8_t buf[CST3530_INFO_SIZE]{};
  i2c::ErrorCode err = this->command_(CST3530_CMD_INFO, buf, sizeof(buf));

  // Gueltige Info-Antwort hat an Byte 2/3 den Marker 0xCA 0xCA
  if (err != i2c::ERROR_OK || buf[2] != 0xCA || buf[3] != 0xCA) {
    if (++this->setup_attempts_ < CST3530_SETUP_ATTEMPTS) {
      ESP_LOGD(TAG, "Info attempt %u failed (err=%d), retrying", this->setup_attempts_, err);
      this->set_timeout(CST3530_RETRY_MS, [this] { this->continue_setup_(); });
      return;
    }
    ESP_LOGE(TAG, "No valid CST3530 info response (err=%d)", err);
    this->mark_failed();
    return;
  }

  this->chip_id_ = (uint32_t) buf[3] << 24 | (uint32_t) buf[2] << 16 | (uint32_t) buf[1] << 8 | buf[0];
  this->key_count_ = buf[27];
  this->res_x_ = buf[28] | (buf[29] << 8);
  this->res_y_ = buf[30] | (buf[31] << 8);
  this->fw_version_ = (uint32_t) buf[35] << 24 | (uint32_t) buf[34] << 16 | (uint32_t) buf[33] << 8 | buf[32];
  this->project_id_ = (uint32_t) buf[39] << 24 | (uint32_t) buf[38] << 16 | (uint32_t) buf[37] << 8 | buf[36];
  ESP_LOGI(TAG, "CST3530 found: ID 0x%08" PRIX32 ", FW 0x%08" PRIX32 ", resolution %ux%u, keys %u", this->chip_id_,
           this->fw_version_, this->res_x_, this->res_y_, this->key_count_);

  // Ohne calibration: im YAML die Aufloesung vom Chip uebernehmen (Fallback: Display-Masse)
  if (this->x_raw_max_ == 0 || this->y_raw_max_ == 0) {
    if (this->res_x_ != 0 && this->res_y_ != 0) {
      this->x_raw_max_ = this->res_x_;
      this->y_raw_max_ = this->res_y_;
    } else if (this->display_ != nullptr) {
      this->x_raw_max_ = this->display_->get_native_width();
      this->y_raw_max_ = this->display_->get_native_height();
    }
    if (this->swap_x_y_)
      std::swap(this->x_raw_max_, this->y_raw_max_);
  }

  if (this->interrupt_pin_ != nullptr) {
    this->interrupt_pin_->setup();
    this->attach_interrupt_(this->interrupt_pin_, gpio::INTERRUPT_FALLING_EDGE);
  }

  this->setup_complete_ = true;
}

void CST3530Touchscreen::update_touches() {
  // Standard: Touch-Zustand unveraendert lassen; nur ein sauber gelesener Rahmen darf ihn aendern
  this->skip_update_ = true;
  if (!this->setup_complete_)
    return;

  uint8_t buf[CST3530_READ_SIZE]{};
  if (this->command_(CST3530_CMD_READ, buf, sizeof(buf)) != i2c::ERROR_OK) {
    ESP_LOGW(TAG, "Failed to read touch data");
    this->status_set_warning();
    this->command_(CST3530_CMD_CLEAR);
    return;
  }
  this->status_clear_warning();

  // Byte 2 != 0xFF: kein Touch-Rahmen vorhanden -> "nicht beruehrt"
  if (buf[2] != 0xFF) {
    this->skip_update_ = false;
    this->command_(CST3530_CMD_CLEAR);
    return;
  }

  uint8_t touch_cnt = buf[3] & 0x0F;
  uint8_t key_cnt = buf[3] >> 4;

  if (touch_cnt == 0) {
    this->skip_update_ = false;
    this->command_(CST3530_CMD_CLEAR);
    return;
  }

  // Tasten- und Punktdaten liegen in 5-Byte-Bloecken ab Byte 4; alles muss in den 32-Byte-Puffer passen
  size_t payload_len = (key_cnt + touch_cnt) * 5;
  if (touch_cnt > CST3530_MAX_POINTS || 4 + payload_len > sizeof(buf)) {
    ESP_LOGW(TAG, "Invalid frame: %u points, %u keys", touch_cnt, key_cnt);
    this->command_(CST3530_CMD_CLEAR);
    return;
  }

  uint16_t expected = buf[0] | (buf[1] << 8);
  uint16_t actual = checksum16(0x55, &buf[4], payload_len);
  if (expected != actual) {
    ESP_LOGW(TAG, "Checksum mismatch: frame 0x%04X, computed 0x%04X", expected, actual);
    this->command_(CST3530_CMD_CLEAR);
    return;
  }

  this->skip_update_ = false;
  for (uint8_t i = 0; i < touch_cnt; i++) {
    size_t idx = (key_cnt + i) * 5;
    uint8_t event = buf[idx + 8] >> 4;
    if (event == 0)  // Finger abgehoben
      continue;
    uint8_t id = buf[idx + 8] & 0x0F;
    int16_t x = buf[idx + 4] | ((buf[idx + 7] & 0x0F) << 8);
    int16_t y = buf[idx + 5] | ((buf[idx + 7] & 0xF0) << 4);
    int16_t z = buf[idx + 6];
    this->add_raw_touch_position_(id, x, y, z);
  }

  this->command_(CST3530_CMD_CLEAR);
}

i2c::ErrorCode CST3530Touchscreen::command_(uint32_t cmd, uint8_t *read_data, size_t read_len) {
  const uint8_t data[4] = {(uint8_t) (cmd >> 24), (uint8_t) (cmd >> 16), (uint8_t) (cmd >> 8), (uint8_t) cmd};
  if (read_data == nullptr)
    return this->write(data, sizeof(data));
  return this->write_read(data, sizeof(data), read_data, read_len);
}

void CST3530Touchscreen::dump_config() {
  ESP_LOGCONFIG(TAG, "CST3530 Touchscreen:");
  LOG_I2C_DEVICE(this);
  LOG_PIN("  Interrupt Pin: ", this->interrupt_pin_);
  LOG_PIN("  Reset Pin: ", this->reset_pin_);
  ESP_LOGCONFIG(TAG, "  Chip ID: 0x%08" PRIX32 ", Project ID: 0x%08" PRIX32 ", FW: 0x%08" PRIX32, this->chip_id_,
                this->project_id_, this->fw_version_);
  ESP_LOGCONFIG(TAG, "  Chip resolution: %u x %u, raw max X/Y: %d/%d", this->res_x_, this->res_y_, this->x_raw_max_,
                this->y_raw_max_);
}

}  // namespace esphome::cst3530
