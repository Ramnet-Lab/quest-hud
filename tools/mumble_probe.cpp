// Second Mumble user for testing the HUD radio without another person:
// joins a server, optionally transmits a test tone, and prints who is in the
// channel and how much voice it hears.
//
//   build/mumble_probe <host> [port] [name] [tone-seconds]
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

#include "radio/radio.h"

int main(int argc, char** argv) {
  if (argc < 2) {
    std::fprintf(stderr, "usage: mumble_probe <host> [port] [name] [tone-seconds]\n");
    return 2;
  }
  hud::MumbleClient::Config cfg;
  cfg.host = argv[1];
  cfg.port = argc > 2 ? std::atoi(argv[2]) : 64738;
  cfg.username = argc > 3 ? argv[3] : "PROBE";
  const int tone = argc > 4 ? std::atoi(argv[4]) : 0;

  hud::Radio radio({.audio = false, .tone = true});
  radio.connect(cfg);
  for (int t = 0; t < 600; ++t) {  // up to 60 s
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    const auto s = radio.client().snapshot();
    if (s.state == hud::MumbleClient::State::Failed) {
      std::printf("failed: %s\n", s.error.c_str());
      return 1;
    }
    if (s.state != hud::MumbleClient::State::Connected) continue;
    const int seconds = t / 10;
    radio.setLatch(seconds >= 2 && seconds < 2 + tone);
    if (t % 10 == 0) {
      std::string users;
      for (const auto& u : s.users) users += " " + u.name + (u.talking ? "(talking)" : "");
      std::printf("t=%2ds channel=%s users:%s | sent %d heard %d\n", seconds, s.channel.c_str(), users.c_str(),
                  radio.framesSent(), radio.framesReceived());
      std::fflush(stdout);
    }
  }
  return 0;
}
