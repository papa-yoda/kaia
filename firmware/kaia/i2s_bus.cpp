#include "i2s_bus.h"

#include <Arduino.h>

namespace kaia {
namespace {
bool busReady = false;
}

bool i2sBusBegin() {
  if (busReady) return true;
  const i2s_config_t config = {
      .mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_RX |
                                      I2S_MODE_TX),
      .sample_rate = kI2sBusRate,
      .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
      .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
      .communication_format = I2S_COMM_FORMAT_STAND_I2S,
      .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
      .dma_buf_count = 8,
      .dma_buf_len = 256,
      .use_apll = false,
      .tx_desc_auto_clear = true,
      .fixed_mclk = 0,
      .mclk_multiple = I2S_MCLK_MULTIPLE_256,
      .bits_per_chan = I2S_BITS_PER_CHAN_32BIT,
  };
  const i2s_pin_config_t pins = {
      .mck_io_num = I2S_PIN_NO_CHANGE,
      .bck_io_num = kI2sPinBclk,
      .ws_io_num = kI2sPinLrclk,
      .data_out_num = kI2sPinDout,
      .data_in_num = kI2sPinDin,
  };
  if (i2s_driver_install(kI2sBusPort, &config, 0, nullptr) != ESP_OK) {
    Serial.println("Audio: I2S driver install failed.");
    return false;
  }
  if (i2s_set_pin(kI2sBusPort, &pins) != ESP_OK) {
    Serial.println("Audio: I2S pin configuration failed.");
    i2s_driver_uninstall(kI2sBusPort);
    return false;
  }
  if (i2s_start(kI2sBusPort) != ESP_OK) {
    Serial.println("Audio: I2S start failed.");
    i2s_driver_uninstall(kI2sBusPort);
    return false;
  }
  busReady = true;
  Serial.println("Audio: shared I2S bus ready (16 kHz, mic + amp).");
  return true;
}

void i2sBusZeroDma() {
  if (busReady) i2s_zero_dma_buffer(kI2sBusPort);
}

}  // namespace kaia
