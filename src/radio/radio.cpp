#include "radio/radio.h"

#include <miniaudio.h>
#include <opus.h>

#include <algorithm>
#include <chrono>
#include <cmath>

#include "core/log.h"

namespace hud {
namespace {

constexpr size_t kPrebuffer = 3 * Radio::kFrame;  // 60 ms before a voice starts playing
constexpr size_t kMaxQueued = 25 * Radio::kFrame; // 500 ms: beyond this, drop the oldest
constexpr size_t kMaxMic = 10 * Radio::kFrame;

void callback(ma_device* device, void* out, const void* in, ma_uint32 frames) {
  static_cast<Radio*>(device->pUserData)->process(static_cast<float*>(out), static_cast<const float*>(in), frames);
}

}  // namespace

Radio::Radio(Options options)
    : options_(options),
      client_([this](const mumble::Voice& v) { onVoice(v); },
              [this](const std::string& from, const std::string& text) {
                std::lock_guard lock(textMutex_);
                lastText_ = {from, text};
              }) {
  int err = 0;
  encoder_ = opus_encoder_create(kRate, 1, OPUS_APPLICATION_VOIP, &err);
  if (err != OPUS_OK) {
    HUD_WARN("radio: opus encoder: %s", opus_strerror(err));
    encoder_ = nullptr;
  } else {
    opus_encoder_ctl(encoder_, OPUS_SET_BITRATE(24000));
  }

  if (options_.audio) {
    auto* dev = new ma_device;
    // The tone needs no microphone, so no microphone permission either.
    ma_device_config cfg = ma_device_config_init(options_.tone ? ma_device_type_playback : ma_device_type_duplex);
    cfg.sampleRate = kRate;
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 1;
    cfg.capture.format = ma_format_f32;
    cfg.capture.channels = 1;
    cfg.dataCallback = callback;
    cfg.pUserData = this;
    if (ma_device_init(nullptr, &cfg, dev) != MA_SUCCESS || ma_device_start(dev) != MA_SUCCESS) {
      HUD_WARN("radio: cannot open audio device; voice is received but not played");
      delete dev;
    } else {
      device_ = dev;
    }
  }
  encodeThread_ = std::thread([this] { encodeLoop(); });
}

Radio::~Radio() {
  stop_ = true;
  if (encodeThread_.joinable()) encodeThread_.join();
  if (device_) {
    ma_device_uninit(static_cast<ma_device*>(device_));
    delete static_cast<ma_device*>(device_);
  }
  client_.disconnect();
  for (auto& [s, sp] : speakers_) opus_decoder_destroy(sp.decoder);
  if (encoder_) opus_encoder_destroy(encoder_);
}

std::pair<std::string, std::string> Radio::lastText() const {
  std::lock_guard lock(textMutex_);
  return lastText_;
}

void Radio::process(float* out, const float* in, uint32_t frames) {
  if (in && transmit_ && !options_.tone) {
    std::lock_guard lock(micMutex_);
    mic_.insert(mic_.end(), in, in + frames);
    while (mic_.size() > kMaxMic) mic_.pop_front();
  }
  if (!out) return;
  std::fill(out, out + frames, 0.0f);
  std::lock_guard lock(speakerMutex_);
  for (auto& [session, sp] : speakers_) {
    if (!sp.playing) {
      if (sp.samples.size() < kPrebuffer && !(sp.ended && !sp.samples.empty())) continue;
      sp.playing = true;
    }
    const size_t n = std::min<size_t>(frames, sp.samples.size());
    for (size_t i = 0; i < n; ++i) out[i] += sp.samples[i];
    sp.samples.erase(sp.samples.begin(), sp.samples.begin() + static_cast<long>(n));
    if (sp.samples.empty()) sp.playing = false;  // rebuffer after a gap
  }
  for (uint32_t i = 0; i < frames; ++i) out[i] = std::clamp(out[i], -1.0f, 1.0f);
}

void Radio::onVoice(const mumble::Voice& v) {
  ++framesReceived_;
  std::lock_guard lock(speakerMutex_);
  Speaker& sp = speakers_[v.session];
  if (!sp.decoder) {
    int err = 0;
    sp.decoder = opus_decoder_create(kRate, 1, &err);
    if (err != OPUS_OK) {
      sp.decoder = nullptr;
      return;
    }
  }
  if (!v.opus.empty()) {
    float pcm[5760];  // 120 ms, Opus's largest frame
    const int n = opus_decode_float(sp.decoder, reinterpret_cast<const unsigned char*>(v.opus.data()),
                                    static_cast<opus_int32>(v.opus.size()), pcm, 5760, 0);
    if (n > 0) sp.samples.insert(sp.samples.end(), pcm, pcm + n);
    while (sp.samples.size() > kMaxQueued) sp.samples.pop_front();
  }
  sp.ended = v.terminator;
}

void Radio::sendFrame(const float* pcm, bool terminator) {
  if (!encoder_) return;
  unsigned char packet[1275];
  const int n = opus_encode_float(encoder_, pcm, kFrame, packet, sizeof packet);
  if (n < 0) return;
  client_.sendVoice(mumble::encodeVoice(sequence_, {reinterpret_cast<char*>(packet), static_cast<size_t>(n)}, terminator));
  sequence_ += kFrame / 480;  // the sequence counts 10 ms units
  ++framesSent_;
}

void Radio::encodeLoop() {
  using clock = std::chrono::steady_clock;
  auto nextTone = clock::now();
  std::vector<float> frame(kFrame);
  while (!stop_) {
    const bool tx = transmit_ && client_.state() == MumbleClient::State::Connected;
    if (tx && options_.tone) {
      // A 600 Hz test tone at real-time pace, one frame per 20 ms.
      if (clock::now() >= nextTone) {
        for (int i = 0; i < kFrame; ++i) {
          frame[i] = 0.25f * static_cast<float>(std::sin(tonePhase_));
          tonePhase_ += 2 * 3.14159265358979 * 600 / kRate;
        }
        tonePhase_ = std::fmod(tonePhase_, 2 * 3.14159265358979);
        sendFrame(frame.data(), false);
        nextTone += std::chrono::milliseconds(20);
      }
    } else if (tx) {
      std::unique_lock lock(micMutex_);
      while (mic_.size() >= static_cast<size_t>(kFrame)) {
        std::copy(mic_.begin(), mic_.begin() + kFrame, frame.begin());
        mic_.erase(mic_.begin(), mic_.begin() + kFrame);
        lock.unlock();
        sendFrame(frame.data(), false);
        lock.lock();
      }
    } else {
      nextTone = clock::now();
    }
    if (wasTransmitting_ && !tx) {
      // End of transmission: one silent frame flagged as the last.
      std::fill(frame.begin(), frame.end(), 0.0f);
      sendFrame(frame.data(), true);
      std::lock_guard lock(micMutex_);
      mic_.clear();
    }
    wasTransmitting_ = tx;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
}

}  // namespace hud
