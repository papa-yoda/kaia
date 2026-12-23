#include "mic.h"

#include <Wire.h>

#include <SparkFun_WM8960_Arduino_Library.h>

namespace bloke {
namespace {

// I2S0, ESP32 master RX. Verified bench wiring; do not change.
constexpr i2s_port_t kI2sPort = I2S_NUM_0;
constexpr int kPinBclk = 26;
constexpr int kPinLrclk = 25;
constexpr int kPinDin = 27;

// WM8960 bench codec on I2C. When nothing ACKs at 0x1A a direct I2S
// microphone (SPH0645) is assumed and capture works without any codec.
constexpr int kPinSda = 32;
constexpr int kPinScl = 33;
constexpr uint8_t kCodecAddress = 0x1A;

// One capture read: 256 stereo frames of 32-bit samples (16 ms at 16 kHz).
constexpr std::size_t kStereoFramesPerRead = 256;
constexpr uint32_t kI2sReadTimeoutMs = 20;   // Bounds stop() latency.
constexpr uint32_t kTaskStackBytes = 4096;
constexpr UBaseType_t kTaskPriority = 2;
constexpr uint32_t kStopWaitMs = 200;

WM8960 codec;

}  // namespace

bool I2sAudioSource::prepareCodec() {
  if (codec_checked_) return true;

  Wire.begin(kPinSda, kPinScl);
  Wire.beginTransmission(kCodecAddress);
  if (Wire.endTransmission() != 0) {
    codec_checked_ = true;  // No codec on the bus: never probe again.
    Serial.println("Audio: no WM8960 codec; using direct I2S microphone.");
    return true;
  }

  if (!codec.begin(Wire)) {
    // Stay unchecked so the next start() retries the codec init.
    Serial.println("Audio: WM8960 codec present but begin() failed.");
    return false;
  }
  // Analog mic path: bias, PGAs, 12 dB volume, 29 dB boost, into the ADCs.
  codec.enableVREF();
  codec.enableVMID();
  codec.enableMicBias();
  codec.setMicBiasVoltage(WM8960_MIC_BIAS_VOLTAGE_0_9_AVDD);
  codec.enableLMIC();
  codec.enableRMIC();
  codec.connectLMN1();
  codec.connectRMN1();
  codec.pgaLeftNonInvSignalSelect(WM8960_PGAL_VMID);
  codec.pgaRightNonInvSignalSelect(WM8960_PGAR_VMID);
  codec.disableLINMUTE();
  codec.disableRINMUTE();
  codec.setLINVOLDB(12.0);
  codec.setRINVOLDB(12.0);
  codec.setLMICBOOST(WM8960_MIC_BOOST_GAIN_29DB);
  codec.setRMICBOOST(WM8960_MIC_BOOST_GAIN_29DB);
  codec.connectLMIC2B();
  codec.connectRMIC2B();
  codec.enableAINL();
  codec.enableAINR();
  codec.setAdcLeftDigitalVolumeDB(0.0);
  codec.setAdcRightDigitalVolumeDB(0.0);
  codec.enableAdcLeft();
  codec.enableAdcRight();
  // Clock: 24 MHz HAT oscillator -> PLL /2 prescale, fractional N=8,
  // K=0x3126E8 -> 98.304 MHz VCO, /4 fixed, /2 SYSCLKDIV = 12.288 MHz
  // SYSCLK, /3 ADCDIV = 4.096 MHz = 256 * 16 kHz. DAC/HP/speaker stay off.
  codec.enablePLL();
  codec.setPLLPRESCALE(WM8960_PLLPRESCALE_DIV_2);
  codec.setSMD(WM8960_PLL_MODE_FRACTIONAL);
  codec.setCLKSEL(WM8960_CLKSEL_PLL);
  codec.setSYSCLKDIV(WM8960_SYSCLK_DIV_BY_2);
  codec.setPLLN(8);
  codec.setPLLK(0x31, 0x26, 0xE8);
  codec.setADCDIV(3);
  codec.setDACDIV(3);
  codec.setWL(WM8960_WL_16BIT);
  codec.enablePeripheralMode();

  codec_checked_ = true;  // Latch only after a fully successful init.
  codec_configured_ = true;
  Serial.println("Audio: WM8960 codec configured (16 kHz I2S).");
  return true;
}

bool I2sAudioSource::installI2s() {
  const i2s_config_t config = {
      .mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_RX),
      .sample_rate = 16000,
      .bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT,
      .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
      .communication_format = I2S_COMM_FORMAT_STAND_I2S,
      .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
      .dma_buf_count = 8,
      .dma_buf_len = 256,
      .use_apll = false,
      .tx_desc_auto_clear = false,
      .fixed_mclk = 0,
      .mclk_multiple = I2S_MCLK_MULTIPLE_256,
      .bits_per_chan = I2S_BITS_PER_CHAN_32BIT,
  };
  const i2s_pin_config_t pins = {
      .mck_io_num = I2S_PIN_NO_CHANGE,
      .bck_io_num = kPinBclk,
      .ws_io_num = kPinLrclk,
      .data_out_num = I2S_PIN_NO_CHANGE,
      .data_in_num = kPinDin,
  };
  if (i2s_driver_install(kI2sPort, &config, 0, nullptr) != ESP_OK) {
    Serial.println("Audio: I2S driver install failed.");
    return false;
  }
  i2s_installed_ = true;
  if (i2s_set_pin(kI2sPort, &pins) != ESP_OK) {
    Serial.println("Audio: I2S pin configuration failed.");
    i2s_driver_uninstall(kI2sPort);
    i2s_installed_ = false;
    return false;
  }
  return true;
}

void I2sAudioSource::captureLoop() {
  int32_t rx[2 * kStereoFramesPerRead];
  uint8_t mono[2 * kStereoFramesPerRead];
  while (active_) {
    std::size_t bytesRead = 0;
    i2s_read(kI2sPort, rx, sizeof(rx), &bytesRead,
             pdMS_TO_TICKS(kI2sReadTimeoutMs));
    const std::size_t frames = bytesRead / (2 * sizeof(int32_t));
    for (std::size_t i = 0; i < frames; ++i) {
      // Left channel (DIN on the L/R-select-low slot), top 16 bits.
      const int16_t s = static_cast<int16_t>(rx[2 * i] >> 16);
      mono[2 * i] = static_cast<uint8_t>(s & 0xFF);
      mono[2 * i + 1] = static_cast<uint8_t>((s >> 8) & 0xFF);
    }
    if (frames) {
      xSemaphoreTake(ring_mutex_, portMAX_DELAY);
      ring_.write(mono, frames * 2);
      xSemaphoreGive(ring_mutex_);
    }
  }
}

void I2sAudioSource::captureTaskMain(void* arg) {
  auto* self = static_cast<I2sAudioSource*>(arg);
  self->captureLoop();
  self->task_ = nullptr;
  xSemaphoreGive(self->exit_sem_);
  vTaskDelete(nullptr);
}

bool I2sAudioSource::start() {
  if (active_) return true;
  if (!prepareCodec()) return false;

  if (!ring_mutex_) {
    ring_mutex_ = xSemaphoreCreateMutex();
    if (!ring_mutex_) {
      Serial.println("Audio: ring mutex creation failed.");
      return false;
    }
  }
  if (!exit_sem_) {
    exit_sem_ = xSemaphoreCreateBinary();
    if (!exit_sem_) {
      Serial.println("Audio: exit semaphore creation failed.");
      return false;
    }
  }
  if (!i2s_installed_ && !installI2s()) return false;

  // Drop anything a previous recording left behind.
  while (xSemaphoreTake(exit_sem_, 0) == pdTRUE) {
  }
  xSemaphoreTake(ring_mutex_, portMAX_DELAY);
  ring_.clear();
  xSemaphoreGive(ring_mutex_);
  i2s_zero_dma_buffer(kI2sPort);
  // i2s_driver_install starts the peripheral only on the first install;
  // stop() calls i2s_stop, so every recording needs an explicit start.
  if (i2s_start(kI2sPort) != ESP_OK) {
    Serial.println("Audio: I2S start failed.");
    return false;
  }

  active_ = true;
  if (xTaskCreate(captureTaskMain, "mic", kTaskStackBytes, this, kTaskPriority,
                  &task_) != pdPASS) {
    active_ = false;
    Serial.println("Audio: capture task creation failed.");
    return false;
  }
  return true;
}

void I2sAudioSource::stop() {
  if (!active_ && !task_) return;
  active_ = false;
  // i2s_read wakes within its 20 ms timeout, so the task exits promptly;
  // never call i2s_stop while a read could still be blocked.
  if (exit_sem_ &&
      xSemaphoreTake(exit_sem_, pdMS_TO_TICKS(kStopWaitMs)) != pdTRUE) {
    Serial.println("Audio: capture task did not exit in time.");
  }
  if (i2s_installed_) {
    i2s_stop(kI2sPort);
    i2s_zero_dma_buffer(kI2sPort);
  }
}

std::size_t I2sAudioSource::read(uint8_t* buffer, std::size_t maxBytes) {
  if (!ring_mutex_) return 0;
  xSemaphoreTake(ring_mutex_, portMAX_DELAY);
  const std::size_t bytes = ring_.read(buffer, maxBytes);
  xSemaphoreGive(ring_mutex_);
  return bytes;
}

}  // namespace bloke
