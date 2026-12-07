#include "spot/spotter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "nav/mgrs.h"
#include "vision/target_extent.h"
#include "spot/triangulate.h"

namespace hud {

void Spotter::track(const GeoFrame& geo, Vec3 aimOrigin, Vec3 aimDir) {
  geo_ = geo;
  aimOrigin_ = aimOrigin;
  aimDir_ = aimDir;
  if (pending_ && geo.valid()) {
    pending_->observer = geo.origin();
    pending_->bearing = geo.trueBearing(aimDir);
    pending_->origin = aimOrigin;
    pending_->dir = aimDir;
  }
}

std::string Spotter::mark(std::optional<float> range) {
  if (!geo_ || !geo_->valid()) return "error: no position or heading fix";
  const Vec3 origin = aimOrigin_, dir = aimDir_;
  pending_ = Pending{geo_->origin(), geo_->trueBearing(dir), kDefaultRange, origin, dir};
  if (range) return placeAt(SpotMethod::Dialled, std::clamp(*range, kMinRange, kMaxRange));
  if (finder_) {
    if (const auto r = finder_->range(origin, dir)) {
      return placeAt(SpotMethod::Depth, std::clamp(*r, kMinRange, kMaxRange));
    }
  }
  if (camera_) {
    const std::string r = autoRange();
    if (pending_->autoRanged) return r + "; trigger to place, stick to adjust";
    return r + "; dial range, trigger to place, A for a line, B to cancel";
  }
  char buf[96];
  std::snprintf(buf, sizeof buf, "bearing %03.0f: dial range, trigger to place, A for a line, B to cancel",
                pending_->bearing);
  return buf;
}

std::string Spotter::setTarget(const std::string& name) {
  static const struct { const char* name; float height; } kPresets[] = {
      {"person", 1.75f}, {"kneeling", 1.1f}, {"head", 0.25f}, {"vehicle", 1.5f}, {"car", 1.5f},
      {"truck", 3.0f},   {"door", 2.0f}};
  for (const auto& p : kPresets) {
    if (name == p.name) {
      targetName_ = p.name;
      targetHeight_ = p.height;
      return "target " + targetName_ + " " + std::to_string(targetHeight_).substr(0, 4) + " m";
    }
  }
  char* end = nullptr;
  const float h = std::strtof(name.c_str(), &end);
  if (*end || h < 0.05f || h > 100) return "error: target person|kneeling|head|vehicle|car|truck|door|<metres>";
  targetName_ = name + " m";
  targetHeight_ = h;
  return "target " + targetName_;
}

float Spotter::bracketAngle() const {
  if (!pending_ || pending_->range <= 0) return 0;
  return 2 * std::atan(targetHeight_ / 2 / pending_->range);
}

std::string Spotter::autoRange() {
  if (!pending_) return "error: no spot pending";
  if (!camera_ || !geo_) return "error: no camera";
  const auto frame = camera_->latest(geo_->head());
  if (!frame) return "error: no camera image";
  const auto seed = worldToPixel(*frame, pending_->dir);
  if (!seed) return "error: aim is outside the camera view";
  const int sx = static_cast<int>(seed->first), sy = static_cast<int>(seed->second);
  const auto e = findTargetExtent(frame->image, sx, sy);
  if (!e) return "auto range: no clear target edges at the aim point";
  // Angle between the top edge of the top row and the bottom edge of the bottom row.
  const Vec3 top = pixelToWorld(*frame, static_cast<float>(sx), static_cast<float>(e->top));
  const Vec3 bottom = pixelToWorld(*frame, static_cast<float>(sx), static_cast<float>(e->bottom + 1));
  const float cosA = std::clamp(top.x * bottom.x + top.y * bottom.y + top.z * bottom.z, -1.0f, 1.0f);
  const float angle = std::acos(cosA);
  if (angle <= 0) return "auto range: target too small";
  pending_->range = std::clamp(targetHeight_ / 2 / std::tan(angle / 2), kMinRange, kMaxRange);
  pending_->autoRanged = true;
  pending_->pixels = e->height();
  char buf[128];
  std::snprintf(buf, sizeof buf, "auto range %.0f m (%s, %d px tall)", pending_->range, targetName_.c_str(),
                e->height());
  return buf;
}

void Spotter::dial(float stick, float dt) {
  if (!pending_ || std::abs(stick) < 0.25f) return;
  pending_->autoRanged = false;  // the user is fitting the brackets by eye now
  // Exponential: full stick doubles (or halves) the range per second.
  pending_->range = std::clamp(pending_->range * std::exp2(stick * dt), kMinRange, kMaxRange);
}

std::string Spotter::setRange(float metres) {
  if (!pending_) return "error: no spot pending";
  pending_->autoRanged = false;
  pending_->range = std::clamp(metres, kMinRange, kMaxRange);
  char buf[48];
  std::snprintf(buf, sizeof buf, "range %.0f m", pending_->range);
  return buf;
}

std::string Spotter::place() {
  if (!pending_) return "error: no spot pending";
  return placeAt(pending_->autoRanged ? SpotMethod::Stadiametric : SpotMethod::Dialled, pending_->range);
}

std::string Spotter::placeAt(SpotMethod method, float range) {
  const Pending p = *pending_;
  pending_.reset();
  const double b = p.bearing * 3.14159265358979323846 / 180;
  Spot s;
  s.pos = mercator::offsetMetres(p.observer, range * std::sin(b), range * std::cos(b));
  s.bearing = p.bearing;
  s.range = range;
  s.method = method;
  s.affiliation = affiliation;
  const Spot& added = store_.add(std::move(s));
  char buf[128];
  std::snprintf(buf, sizeof buf, "%s %s at %s, %.0f m %s", added.label.c_str(), affiliationName(added.affiliation),
                formatMgrs(toMgrs(added.pos)).c_str(), range, methodName(method));
  return buf;
}

std::string Spotter::placeLine() {
  if (!pending_) return "error: no spot pending";
  const Pending p = *pending_;
  pending_.reset();
  const std::time_t now = std::time(nullptr);

  // Newest local bearing line that crosses this one well.
  const std::vector<Spot>& all = store_.all();
  for (auto it = all.rbegin(); it != all.rend(); ++it) {
    if (it->remote || !it->isLine() || std::difftime(now, it->time) > kLineMaxAge) continue;
    const auto hit = intersectBearings({it->pos, it->bearing}, {p.observer, p.bearing});
    if (!hit) continue;
    Spot s = *it;
    s.range = distanceMetres(s.pos, *hit);
    s.bearing = bearingDeg(s.pos, *hit);
    s.pos = *hit;
    s.method = SpotMethod::Triangulated;
    s.time = now;
    store_.replace(s);
    return s.label + " triangulated at " + formatMgrs(toMgrs(s.pos));
  }

  Spot s;
  s.pos = p.observer;
  s.bearing = p.bearing;
  s.method = SpotMethod::BearingOnly;
  s.affiliation = affiliation;
  const Spot& added = store_.add(std::move(s));
  char buf[128];
  std::snprintf(buf, sizeof buf, "%s bearing line %03.0f; take a second bearing from 10+ m away to fix it",
                added.label.c_str(), added.bearing);
  return buf;
}

bool Spotter::handleInput(const InputEvents& in, float dt) {
  if (!pending_) {
    if (!in.select) return false;
    message_ = mark();
    return true;
  }
  dial(in.rightY, dt);
  if (in.select) message_ = place();
  else if (in.confirm) message_ = placeLine();
  else if (in.back) {
    cancel();
    message_ = "spot cancelled";
  }
  return true;
}

}  // namespace hud
