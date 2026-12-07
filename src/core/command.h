#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hud {

// A text command for the HUD: "open map pip", "app notes add buy milk".
// The desktop console, scripted tests and (next milestone) Jarvis tool
// calls all drive the HUD through this one path.
struct Command {
  std::string verb;
  std::vector<std::string> args;

  // Arguments from index `from` joined with spaces (free text such as a note).
  std::string rest(size_t from) const;
};

std::optional<Command> parseCommand(std::string_view line);

// Thread-safe hand-off from input threads to the frame loop.
class CommandQueue {
 public:
  void push(Command c);
  std::vector<Command> drain();

 private:
  std::mutex mutex_;
  std::vector<Command> pending_;
};

}  // namespace hud
