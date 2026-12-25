#include "mic.h"

#include "i2s_bus.h"

#include <cmath>

namespace kaia {
namespace {

// One capture read: 256 stereo frames of 32-bit samples (16 ms at 16 kHz).
constexpr std::size_t kStereoFramesPerRead = 256;
constexpr uint32_t kI2sReadTimeoutMs = 20;   // Bounds stop() latency.
constexpr uint32_t kTaskStackBytes = 4096;
constexpr UBaseType_t kTaskPriority = 2;
constexpr uint32_t kStopWaitMs = 200;

}  // namespace

void I2sAudioSource::captureLoop() {
  int32_t rx[2 * kStereoFramesPerRead];
  uint8_t mono[2 * kStereoFramesPerRead];
  uint32_t slotPeakA = 0;
  uint32_t slotPeakB = 0;
  uint32_t pcmPeak = 0;
  double sumSq = 0.0;
  uint32_t sampleCount = 0;
  while (active_) {
    std::size_t bytesRead = 0;
    i2s_read(kI2sBusPort, rx, sizeof(rx), &bytesRead,
             pdMS_TO_TICKS(kI2sReadTimeoutMs));
    const std::size_t frames = bytesRead / (2 * sizeof(int32_t));
    for (std::size_t i = 0; i < frames; ++i) {
      // Legacy I2S_CHANNEL_FMT_RIGHT_LEFT puts the unused channel word first
      // and the SPH0645 (SEL low = left) second. Track both raw peaks so a
      // bench run proves which slot carries the microphone.
      const int32_t rawA = rx[2 * i];
      const int32_t rawB = rx[2 * i + 1];
      const uint32_t magA =
          rawA < 0 ? static_cast<uint32_t>(-static_cast<int64_t>(rawA))
                   : static_cast<uint32_t>(rawA);
      const uint32_t magB =
          rawB < 0 ? static_cast<uint32_t>(-static_cast<int64_t>(rawB))
                   : static_cast<uint32_t>(rawB);
      if (magA > slotPeakA) slotPeakA = magA;
      if (magB > slotPeakB) slotPeakB = magB;
      const int16_t s = sph0645ToPcm16(rawB);
      const uint32_t magPcm =
          s < 0 ? static_cast<uint32_t>(-static_cast<int32_t>(s))
                : static_cast<uint32_t>(s);
      if (magPcm > pcmPeak) pcmPeak = magPcm;
      sumSq += static_cast<double>(s) * static_cast<double>(s);
      ++sampleCount;
      mono[2 * i] = static_cast<uint8_t>(s & 0xFF);
      mono[2 * i + 1] = static_cast<uint8_t>((s >> 8) & 0xFF);
    }
    if (frames) {
      xSemaphoreTake(ring_mutex_, portMAX_DELAY);
      ring_.write(mono, frames * 2);
      xSemaphoreGive(ring_mutex_);
    }
  }
  const int rms =
      sampleCount ? static_cast<int>(std::sqrt(sumSq / sampleCount) + 0.5) : 0;
  Serial.print("Mic slots: a=");
  Serial.print(slotPeakA);
  Serial.print(" b=");
  Serial.print(slotPeakB);
  Serial.print(" peak=");
  Serial.print(pcmPeak);
  Serial.print(" rms=");
  Serial.println(rms);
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
  if (!i2sBusBegin()) return false;

  // Drop anything a previous recording left behind.
  while (xSemaphoreTake(exit_sem_, 0) == pdTRUE) {
  }
  xSemaphoreTake(ring_mutex_, portMAX_DELAY);
  ring_.clear();
  xSemaphoreGive(ring_mutex_);
  i2sBusZeroDma();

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
  // never call i2s_stop while a read could still be blocked. The shared
  // full-duplex bus stays running for the amplifier.
  if (exit_sem_ &&
      xSemaphoreTake(exit_sem_, pdMS_TO_TICKS(kStopWaitMs)) != pdTRUE) {
    Serial.println("Audio: capture task did not exit in time.");
  }
}

std::size_t I2sAudioSource::read(uint8_t* buffer, std::size_t maxBytes) {
  if (!ring_mutex_) return 0;
  xSemaphoreTake(ring_mutex_, portMAX_DELAY);
  const std::size_t bytes = ring_.read(buffer, maxBytes);
  xSemaphoreGive(ring_mutex_);
  return bytes;
}

}  // namespace kaia
