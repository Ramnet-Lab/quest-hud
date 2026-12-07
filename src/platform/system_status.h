#pragma once

#include <optional>
#include <string>

namespace hud {

struct DeviceStatus {
  std::optional<int> batteryPercent;
  bool charging = false;
  std::string network;  // e.g. "WIFI", "OFFLINE"; empty if unknown
};

// Device facts the platform layer provides (Android: BatteryManager,
// ConnectivityManager via JNI; desktop: stand-in values).
class SystemStatus {
 public:
  virtual ~SystemStatus() = default;
  virtual DeviceStatus poll() = 0;
};

}  // namespace hud
