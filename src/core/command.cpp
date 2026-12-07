#include "core/command.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace hud {

std::string Command::rest(size_t from) const {
  std::string out;
  for (size_t i = from; i < args.size(); ++i) {
    if (!out.empty()) out += ' ';
    out += args[i];
  }
  return out;
}

std::optional<Command> parseCommand(std::string_view line) {
  std::istringstream in{std::string(line)};
  Command c;
  if (!(in >> c.verb)) return std::nullopt;
  std::transform(c.verb.begin(), c.verb.end(), c.verb.begin(),
                 [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  for (std::string word; in >> word;) c.args.push_back(word);
  return c;
}

void CommandQueue::push(Command c) {
  std::lock_guard lock(mutex_);
  pending_.push_back(std::move(c));
}

std::vector<Command> CommandQueue::drain() {
  std::lock_guard lock(mutex_);
  return std::exchange(pending_, {});
}

}  // namespace hud
