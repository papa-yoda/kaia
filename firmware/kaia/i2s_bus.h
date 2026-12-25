#pragma once

// Shared I2S0 full-duplex bus for the SPH0645 microphone (RX) and MAX98357A
// amplifier (TX). BCLK GPIO26 and LRCLK GPIO25 are shared; mic DIN is GPIO27
// and amp DIN is GPIO13. Fixed 16 kHz, 32-bit stereo slots (mono PCM is
// expanded to both L/R slots because the amp's GAIN/SD are left open).

#include <cstdint>

#include <driver/i2s.h>

namespace kaia {

constexpr i2s_port_t kI2sBusPort = I2S_NUM_0;
constexpr int kI2sPinBclk = 26;
constexpr int kI2sPinLrclk = 25;
constexpr int kI2sPinDin = 27;
constexpr int kI2sPinDout = 13;
constexpr uint32_t kI2sBusRate = 16000;

// Installs the shared full-duplex driver once and starts it. Safe to call
// from mic and amp; returns false when install/config/start fails.
bool i2sBusBegin();
void i2sBusZeroDma();

}  // namespace kaia
