#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "radio/mumble_client.h"

struct OpusEncoder;
struct OpusDecoder;

namespace hud {

// Push-to-talk radio over Mumble: the headset microphone, Opus at 48 kHz,
// and the mixed voices of everyone else in the channel on the speakers.
class Radio {
 public:
  struct Options {
    bool audio = true;  // open the microphone and speakers (off in tests)
    bool tone = false;  // transmit a test tone instead of the microphone
  };

  explicit Radio(Options options);
  ~Radio();
  Radio(const Radio&) = delete;
  Radio& operator=(const Radio&) = delete;

  void connect(MumbleClient::Config config) { client_.connect(std::move(config)); }
  void disconnect() { client_.disconnect(); }
  MumbleClient& client() { return client_; }
  const MumbleClient& client() const { return client_; }

  // Push to talk: transmits while the button is held or the latch is on
  // ("radio ptt on", for typed control and testing).
  void setButton(bool held) { button_ = held; transmit_ = button_ || latch_; }
  void setLatch(bool on) { latch_ = on; transmit_ = button_ || latch_; }
  bool latched() const { return latch_; }
  bool transmitting() const { return transmit_; }
  bool audioOpen() const { return device_ != nullptr; }
  bool tone() const { return options_.tone; }

  int framesSent() const { return framesSent_; }
  int framesReceived() const { return framesReceived_; }
  // The last text message: sender and text (empty if none).
  std::pair<std::string, std::string> lastText() const;

  static constexpr int kRate = 48000;
  static constexpr int kFrame = 960;  // 20 ms

  // Audio callback (public for the C callback): fills `out` with mixed
  // playback and takes `in` as microphone input; both mono float.
  void process(float* out, const float* in, uint32_t frames);

 private:
  struct Speaker {
    OpusDecoder* decoder = nullptr;
    std::deque<float> samples;
    bool playing = false;  // false while buffering the first 60 ms
    bool ended = false;    // terminator received
  };

  void encodeLoop();
  void onVoice(const mumble::Voice& v);
  void sendFrame(const float* pcm, bool terminator);

  Options options_;
  MumbleClient client_;
  void* device_ = nullptr;  // ma_device
  OpusEncoder* encoder_ = nullptr;
  std::thread encodeThread_;
  std::atomic<bool> stop_{false};
  std::atomic<bool> transmit_{false}, button_{false}, latch_{false};
  std::atomic<int> framesSent_{0}, framesReceived_{0};
  uint64_t sequence_ = 0;
  bool wasTransmitting_ = false;
  double tonePhase_ = 0;

  std::mutex micMutex_;
  std::deque<float> mic_;

  std::mutex speakerMutex_;
  std::map<uint32_t, Speaker> speakers_;

  mutable std::mutex textMutex_;
  std::pair<std::string, std::string> lastText_;
};

}  // namespace hud
