#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace hud {

// Generic plug-in registry. A module registers a factory for itself from its
// own .cpp file (see the HUD_REGISTER_* macros), so adding a module means
// adding one file to the build and nothing else.
template <class Interface>
class Registry {
 public:
  using Factory = std::function<std::unique_ptr<Interface>()>;

  struct Entry {
    std::string name;
    Factory create;
  };

  static bool add(std::string name, Factory factory) {
    entries().push_back({std::move(name), std::move(factory)});
    return true;
  }

  static const std::vector<Entry>& all() { return entries(); }

  static std::vector<std::unique_ptr<Interface>> createAll() {
    std::vector<std::unique_ptr<Interface>> out;
    for (const auto& e : entries()) out.push_back(e.create());
    return out;
  }

 private:
  static std::vector<Entry>& entries() {
    static std::vector<Entry> list;
    return list;
  }
};

}  // namespace hud
