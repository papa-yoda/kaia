#pragma once

// SPH0645 I2S microphone source behind the AudioSource interface. Shares
// the full-duplex I2S0 bus (i2s_bus) with the MAX98357A amplifier. ESP32/
// Arduino only: host tests compile audio.cpp, never this file.

#include "audio.h"

#include <Arduino.h>
#include <driver/i2s.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

namespace kaia {

// Captures 16 kHz mono 16-bit PCM from the SPH0645 I2S mic into a ring
// buffer on a dedicated FreeRTOS task, so TLS/stream stalls in loop()
// never stop capture. read() drains the ring; a slow reader simply loses
// the oldest audio (the ring keeps the newest), never blocks the capture
// task.
class I2sAudioSource final : public AudioSource {
 public:
  I2sAudioSource() = default;
  ~I2sAudioSource() override { stop(); }

  // Ensures the shared I2S bus is running and starts the capture task.
  // Returns false when I2S setup or task/mutex creation fails.
  bool start() override;
  // Signals the capture task to exit and waits for it (i2s_read wakes within
  // its 20 ms timeout). Leaves the shared full-duplex bus running for the
  // amplifier; never calls i2s_stop while i2s_read could be blocked.
  void stop() override;
  // Whole 16-bit frames from the ring (maxBytes rounded down to even).
  // Returns 0 when none is buffered or not capturing.
  std::size_t read(uint8_t* buffer, std::size_t maxBytes) override;

 private:
  static void captureTaskMain(void* arg);
  void captureLoop();

  // The storage is declared before the ring so construction order is safe.
  uint8_t ring_storage_[8192];
  PcmRingBuffer ring_{ring_storage_, sizeof(ring_storage_)};
  SemaphoreHandle_t ring_mutex_ = nullptr;   // Guards ring_ task <-> loop().
  SemaphoreHandle_t exit_sem_ = nullptr;     // Given once when the task exits.
  TaskHandle_t task_ = nullptr;
  volatile bool active_ = false;  // Written by stop(); polled by the task.
};

}  // namespace kaia
