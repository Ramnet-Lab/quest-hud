#pragma once

#include "platform/system_status.h"

namespace hud {

// Desktop stand-in: the simulator has no battery or headset radio to report.
class DesktopSystemStatus final : public SystemStatus {
 public:
  DeviceStatus poll() override;
};

}  // namespace hud
