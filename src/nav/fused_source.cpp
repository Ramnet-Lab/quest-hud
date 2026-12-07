#include "nav/fused_source.h"

#include <cstdio>
#include <cstdlib>

#include "core/geo.h"

namespace hud {

FusedSource::FusedSource(std::unique_ptr<ManualSource> manual,
                         std::vector<std::unique_ptr<PositionSource>> external)
    : manual_(std::move(manual)), external_(std::move(external)) {}

const PositionSource* FusedSource::active() const {
  for (const auto& s : external_) {
    if (s->fix().valid) return s.get();
  }
  return nullptr;
}

std::string_view FusedSource::name() const {
  const PositionSource* s = active();
  return s ? s->name() : manual_->name();
}

void FusedSource::update(const Pose& head, float dt) {
  manual_->update(head, dt);
  for (auto& s : external_) s->update(head, dt);
}

GeoFix FusedSource::fix() const {
  const PositionSource* s = active();
  return s ? s->fix() : manual_->fix();
}

std::string FusedSource::handleCommand(const Command& c) {
  char buf[96];
  if (c.verb == "north" && c.args.size() == 1) {
    char* end = nullptr;
    const float deg = std::strtof(c.args[0].c_str(), &end);
    if (*end) return "error: nav north <degrees>";
    manual_->setNorthOffset(geo::wrap360(deg));
    std::snprintf(buf, sizeof buf, "north offset %.1f", manual_->northOffset());
    return buf;
  }
  if (c.verb == "calibrate") {
    // Hold the phone pointing the way you face, then calibrate: the head
    // heading is shifted to match the phone's compass.
    for (const auto& s : external_) {
      const HeadingFix ext = s->heading();
      if (!ext.valid) continue;
      const float delta = geo::angleDiff(manual_->heading().trueDeg, ext.trueDeg);
      manual_->setNorthOffset(geo::wrap360(manual_->northOffset() + delta));
      std::snprintf(buf, sizeof buf, "north offset %.1f from %.*s", manual_->northOffset(),
                    static_cast<int>(s->name().size()), s->name().data());
      return buf;
    }
    return "error: no external source has a heading";
  }
  if (c.verb == "sources") {
    std::string out = std::string(manual_->name()) + (manual_->fix().valid ? " fix" : " nofix");
    for (const auto& s : external_) {
      out += ", " + std::string(s->name()) + (s->fix().valid ? " fix" : " nofix");
    }
    return out;
  }
  return {};
}

}  // namespace hud
