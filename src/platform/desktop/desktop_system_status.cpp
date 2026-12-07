#include "platform/desktop/desktop_system_status.h"

namespace hud {

DeviceStatus DesktopSystemStatus::poll() {
  DeviceStatus s;
  s.network = "SIM";
  return s;
}

}  // namespace hud
