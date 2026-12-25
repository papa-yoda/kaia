#pragma once

// Device-side audio player: non-blocking status tones, and a Wyoming TTS
// client that streams a reply to the amplifier only when the user asks.
// No speech plays automatically. Bounded buffers; pause/resume/stop keep
// button polling responsive and expose a level for the Play pose.

#include <cstddef>
#include <string>

#include <WiFi.h>

#include "audio_out.h"
#include "chat.h"
#include "stt.h"
#include "tts.h"

namespace kaia {

class AudioPlayer {
 public:
  enum class State { Idle, Playing, Paused, Failed };

  AudioPlayer(const Settings& settings, AudioSink& sink);

  void setVolumeLevel(int level);
  int volumeLevel() const { return volumeLevel_; }

  // Short status tone; disabled when ttsHost is empty (audio off).
  void playTone(ToneKind kind);

  // Connects to the TTS server, sends synthesize and starts streaming.
  // Returns false when audio is disabled or the connection/send fails. Never
  // automatic.
  bool startTts(const std::string& text);
  void pause();
  void resume();
  bool togglePause();  // Returns true when playing after the toggle.
  void stop();
  void pump(unsigned long nowMs);

  State state() const { return state_; }
  bool playing() const { return state_ == State::Playing; }
  bool paused() const { return state_ == State::Paused; }
  bool failed() const { return failed_; }
  float level() const { return level_; }
  // Returns true once when a playback ended or failed.
  bool takeFinished();

 private:
  bool writeAll(const uint8_t* data, std::size_t size);
  bool writeAll(const std::string& text);
  bool processEvents();
  bool processPending();
  void updateLevel(const int16_t* samples, std::size_t count);
  void finish();
  void fail();

  const Settings& settings_;
  AudioSink& sink_;
  WiFiClient client_;
  WyomingParser parser_;
  TtsStream stream_;
  State state_ = State::Idle;
  bool failed_ = false;
  bool finishedPending_ = false;
  bool serverDone_ = false;
  float level_ = 0.0f;
  int volumeLevel_ = 3;
};

}  // namespace kaia
