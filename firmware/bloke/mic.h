#pragma once

// Real microphone for v0.0.4b, behind the same AudioSource interface as
// StubAudioSource, so the Recorder pipeline is unchanged. ESP32/Arduino
// only: host tests compile audio.cpp, never this file.

#include "audio.h"

#include <Arduino.h>
#include <driver/i2s.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

namespace bloke {

// Captures 16 kHz mono 16-bit PCM from an INMP441/SPH0645-class I2S mic
// (or a WM8960 bench codec, auto-detected on I2C) into a ring buffer on a
// dedicated FreeRTOS task, so TLS/stream stalls in loop() never stop
// capture. read() drains the ring; a slow reader simply loses the oldest
// audio (the ring keeps the newest), never blocks the capture task.
class I2sAudioSource final : public AudioSource {
 public:
  I2sAudioSource() = default;
  ~I2sAudioSource() override { stop(); }

  // Detects/configures the codec (first call only), installs the I2S
  // driver and starts the capture task. Returns false when the codec
  // answers but rejects its configuration, or when I2S install/start or
  // task/mutex creation fails.
  bool start() override;
  // Signals the capture task to exit, waits for it (i2s_read wakes within
  // its 20 ms timeout), then stops and zeroes the I2S peripheral. Never
  // calls i2s_stop while i2s_read could be blocked.
  void stop() override;
  // Whole 16-bit frames from the ring (maxBytes rounded down to even).
  // Returns 0 when none is buffered or not capturing.
  std::size_t read(uint8_t* buffer, std::size_t maxBytes) override;
  // True when the WM8960 bench codec was found and initialized.
  bool codecConfigured() const { return codec_configured_; }

 private:
  static void captureTaskMain(void* arg);
  void captureLoop();
  // Wire.begin + one ACK probe at 0x1A; on first detection configures the
  // WM8960 for 16 kHz I2S. Returns false only when a present codec fails
  // to initialize.
  bool prepareCodec();
  bool installI2s();

  // The storage is declared before the ring so construction order is safe.
  uint8_t ring_storage_[8192];
  PcmRingBuffer ring_{ring_storage_, sizeof(ring_storage_)};
  SemaphoreHandle_t ring_mutex_ = nullptr;   // Guards ring_ task <-> loop().
  SemaphoreHandle_t exit_sem_ = nullptr;     // Given once when the task exits.
  TaskHandle_t task_ = nullptr;
  volatile bool active_ = false;  // Written by stop(); polled by the task.
  bool codec_checked_ = false;    // Codec probe/init happens once per boot.
  bool codec_configured_ = false;
  bool i2s_installed_ = false;
};

}  // namespace bloke
