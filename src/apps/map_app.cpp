// Map: slippy-map tiles around the current position, heading-up or
// north-up, with the active route, a heading arrow, scale bar and the
// provider attribution. Left stick pans, right stick zooms; after a pan the
// map snaps back to following the position once the stick is left alone.
#include <algorithm>
#include <cmath>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "apps/hud_app.h"
#include "core/math.h"
#include "hud/draw_util.h"
#include "drone/drone_spotter.h"
#include "hud/drone_overlay.h"
#include "hud/spot_symbol.h"
#include "hud/texture_source.h"
#include "hud/theme.h"
#include "nav/navigator.h"
#include "nav/position_source.h"
#include "nav/tile_store.h"
#include "nav/web_mercator.h"
#include "spot/spot_store.h"
#include "tak/team.h"
#include "spot/spotter.h"

namespace hud {
namespace {

constexpr int kMinZoom = 3;
constexpr int kDefaultZoom = 17;
// Tiles are drawn at twice their world size so labels stay legible in the
// headset (Google tiles come in at 512 px for this, so they stay sharp).
constexpr float kTileScale = 2.0f;
constexpr float kDeadZone = 0.25f;
constexpr float kPanSpeed = 700.0f;      // screen px per second at full stick
constexpr float kZoomRepeat = 0.35f;     // seconds between zoom steps while held
constexpr float kRefollowAfter = 8.0f;   // seconds after the last pan
constexpr ImU32 kRoute = IM_COL32(255, 190, 60, 230);

// Largest round distance (1, 2, 5 x 10^n metres) that fits in maxPx.
float niceScaleMetres(double metresPerPx, float maxPx) {
  const double maxMetres = metresPerPx * maxPx;
  double best = 1;
  for (double decade = 1; decade <= 1e7; decade *= 10) {
    for (double step : {1.0, 2.0, 5.0}) {
      if (step * decade <= maxMetres) best = step * decade;
    }
  }
  return static_cast<float>(best);
}

std::string formatDistance(double m) {
  char buf[32];
  if (m >= 1000) {
    std::snprintf(buf, sizeof buf, "%.1f km", m / 1000);
  } else {
    std::snprintf(buf, sizeof buf, "%.0f m", m);
  }
  return buf;
}

float deadZone(float v) { return std::abs(v) < kDeadZone ? 0.0f : v; }

}  // namespace

class MapApp final : public HudApp {
 public:
  std::string_view id() const override { return "map"; }
  std::string_view title() const override { return "MAP"; }
  int order() const override { return 10; }

  void handleInput(const InputEvents& in, float dt) override {
    // Pan: screen-space stick motion, turned back into map space.
    const float px = deadZone(in.leftX), py = deadZone(in.leftY);
    if (px != 0 || py != 0) {
      const float a = degToRad(rotation_);
      const float sx = px * kPanSpeed * dt, sy = -py * kPanSpeed * dt;  // stick up = map moves up
      const double wx = (sx * std::cos(a) - sy * std::sin(a)) / kTileScale;
      const double wy = (sx * std::sin(a) + sy * std::cos(a)) / kTileScale;
      mercator::Point c = mercator::project(centre_, zoom_);
      centre_ = mercator::unproject({c.x + wx, c.y + wy}, zoom_);
      follow_ = false;
      sincePan_ = 0;
    }
    // Zoom: a step on push, then repeats while held.
    const float zy = deadZone(in.rightY);
    if (std::abs(zy) > 0.6f) {
      zoomHeld_ -= dt;
      if (zoomHeld_ <= 0) {
        zoom_ = std::clamp(zoom_ + (zy > 0 ? 1 : -1), kMinZoom, mercator::kMaxZoom);
        zoomHeld_ = kZoomRepeat;
      }
    } else {
      zoomHeld_ = 0;
    }
  }

  void update(const HudContext& ctx) override {
    fix_ = ctx.position ? ctx.position->fix() : GeoFix{};
    heading_ = ctx.position ? ctx.position->heading() : HeadingFix{};
    sincePan_ += ctx.frame.dt;
    if (!follow_ && fix_.valid && sincePan_ > kRefollowAfter && !pinned_) follow_ = true;
    if (follow_ && fix_.valid) centre_ = {fix_.latitude, fix_.longitude};
    rotation_ = headingUp_ && heading_.valid ? heading_.trueDeg : 0.0f;
  }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 size, const HudContext& ctx) override {
    const ImVec2 end{o.x + size.x, o.y + size.y};
    view_ = {o, size, mercator::project(centre_, zoom_)};
    dl.PushClipRect(o, end, true);
    dl.AddRectFilled(o, end, IM_COL32(0, 20, 14, 170));

    if (ctx.tiles && ctx.textures) {
      drawTiles(dl, *ctx.tiles, *ctx.textures);
    } else {
      label(dl, ctx, {o.x + theme::kMargin, o.y + 140}, theme::kWarn, "NO TILE SOURCE");
    }
    if (ctx.nav) drawRoute(dl, *ctx.nav);
    drawSpots(dl, ctx);
    drawTeam(dl, ctx);
    drawDrone(dl, ctx);
    drawMarker(dl);
    drawOverlay(dl, ctx);
    dl.PopClipRect();
  }

  std::string handleCommand(const Command& c) override {
    if (c.verb == "zoom" && c.args.size() == 1) {
      const std::string& v = c.args[0];
      zoom_ = v == "in" ? zoom_ + 1 : v == "out" ? zoom_ - 1 : std::atoi(v.c_str());
      zoom_ = std::clamp(zoom_, kMinZoom, mercator::kMaxZoom);
      return "zoom " + std::to_string(zoom_);
    }
    if ((c.verb == "centre" || c.verb == "center") && c.args.size() == 2) {
      char* endLat = nullptr;
      char* endLon = nullptr;
      const double lat = std::strtod(c.args[0].c_str(), &endLat);
      const double lon = std::strtod(c.args[1].c_str(), &endLon);
      if (*endLat || *endLon || std::abs(lat) > 85 || std::abs(lon) > 180) {
        return "error: centre <lat> <lon> in degrees";
      }
      centre_ = {lat, lon};
      follow_ = false;
      pinned_ = true;  // stays put until "follow"
      return "centred, follow off";
    }
    if (c.verb == "follow") {
      follow_ = true;
      pinned_ = false;
      return fix_.valid ? "following position" : "follow on, waiting for a position fix";
    }
    if (c.verb == "up" && c.args.size() == 1 && (c.args[0] == "heading" || c.args[0] == "north")) {
      headingUp_ = c.args[0] == "heading";
      return headingUp_ ? "heading up" : "north up";
    }
    return {};  // the router reports what was not understood
  }

 private:
  struct View {
    ImVec2 origin, size;
    mercator::Point centre;  // world px of the screen centre
    ImVec2 mid() const { return {origin.x + size.x / 2, origin.y + size.y / 2}; }
  };

  // World pixel (at the current zoom) to screen, applying the map rotation.
  ImVec2 toScreen(mercator::Point p) const {
    const float a = -degToRad(rotation_);
    const float dx = static_cast<float>(p.x - view_.centre.x) * kTileScale;
    const float dy = static_cast<float>(p.y - view_.centre.y) * kTileScale;
    const ImVec2 m = view_.mid();
    return {m.x + dx * std::cos(a) - dy * std::sin(a), m.y + dx * std::sin(a) + dy * std::cos(a)};
  }
  ImVec2 geoToScreen(LatLon p) const { return toScreen(mercator::project(p, zoom_)); }

  void drawTiles(ImDrawList& dl, TileStore& tiles, TextureSource& tex) {
    // Cover the circle around the view so rotated corners are filled too.
    const double radius = std::hypot(view_.size.x, view_.size.y) / 2 / kTileScale;
    const int t = mercator::kTileSize;
    const auto& c = view_.centre;
    const int x0 = static_cast<int>(std::floor((c.x - radius) / t));
    const int x1 = static_cast<int>(std::floor((c.x + radius) / t));
    const int y0 = static_cast<int>(std::floor((c.y - radius) / t));
    const int y1 = static_cast<int>(std::floor((c.y + radius) / t));
    tiles.noteView(zoom_, mercator::unproject({c.x - radius, c.y - radius}, zoom_),
                   mercator::unproject({c.x + radius, c.y + radius}, zoom_));
    const ImU32 tint = tiles.allowTint() ? theme::kMapTint : IM_COL32_WHITE;

    for (int ty = y0; ty <= y1; ++ty) {
      for (int tx = x0; tx <= x1; ++tx) {
        const double wx = double(tx) * t, wy = double(ty) * t;
        const ImVec2 p0 = toScreen(mercator::Point{wx, wy});
        const ImVec2 p1 = toScreen(mercator::Point{wx + t, wy});
        const ImVec2 p2 = toScreen(mercator::Point{wx + t, wy + t});
        const ImVec2 p3 = toScreen(mercator::Point{wx, wy + t});
        const TileKey key{zoom_, tx, ty};
        ImTextureID id = 0;
        if (auto img = tiles.get(key)) id = tex.texture(tileName(key), *img);
        if (id) {
          dl.AddImageQuad(id, p0, p1, p2, p3, {0, 0}, {1, 0}, {1, 1}, {0, 1}, tint);
        } else {
          dl.AddQuad(p0, p1, p2, p3, theme::kDim, 1.0f);  // still loading
        }
      }
    }
  }

  static std::string tileName(TileKey k) {
    const int n = 1 << k.z;
    return "tile/" + std::to_string(k.z) + "/" + std::to_string(((k.x % n) + n) % n) + "/" +
           std::to_string(k.y);
  }

  void drawRoute(ImDrawList& dl, const Navigator& nav) {
    if (const Route* r = nav.route()) {
      std::vector<ImVec2> pts;
      pts.reserve(r->path.size());
      for (const LatLon& p : r->path) pts.push_back(geoToScreen(p));
      dl.AddPolyline(pts.data(), static_cast<int>(pts.size()), kRoute, ImDrawFlags_None, 10.0f);
    }
    if (const auto dest = nav.destination()) {
      const ImVec2 d = geoToScreen(*dest);
      dl.AddCircleFilled(d, 18, kRoute);
      dl.AddCircle(d, 18, IM_COL32(0, 0, 0, 220), 0, 4);
    }
  }

  // Spots as MIL-STD-2525 frames with their label; bearing lines as rays
  // from where they were taken; a pending spot as a dashed ray to its outline.
  void drawSpots(ImDrawList& dl, const HudContext& ctx) {
    if (!ctx.spots) return;
    constexpr double kLineLength = 3000;  // metres drawn for a bearing line
    for (const Spot& s : ctx.spots->all()) {
      const ImU32 col = affiliationColour(s.affiliation);
      if (s.isLine()) {
        const double b = degToRad(static_cast<float>(s.bearing));
        const LatLon end = mercator::offsetMetres(s.pos, kLineLength * std::sin(b), kLineLength * std::cos(b));
        dl.AddLine(geoToScreen(s.pos), geoToScreen(end), affiliationColour(s.affiliation, 170), 4);
        continue;
      }
      const ImVec2 at = geoToScreen(s.pos);
      drawSpotSymbol(dl, at, 44, s.affiliation);
      dl.AddText(ctx.fonts.body, 30, {at.x + 30, at.y - 15}, col, s.label.c_str());
    }
    if (!ctx.spotter || !ctx.spotter->pending()) return;
    const auto& p = *ctx.spotter->pending();
    const double b = degToRad(static_cast<float>(p.bearing));
    const LatLon at = mercator::offsetMetres(p.observer, p.range * std::sin(b), p.range * std::cos(b));
    const ImVec2 a = geoToScreen(p.observer), z = geoToScreen(at);
    for (int i = 0; i < 20; i += 2) {  // dashed
      const float t0 = i / 20.0f, t1 = (i + 1) / 20.0f;
      dl.AddLine({a.x + (z.x - a.x) * t0, a.y + (z.y - a.y) * t0}, {a.x + (z.x - a.x) * t1, a.y + (z.y - a.y) * t1},
                 affiliationColour(ctx.spotter->affiliation), 4);
    }
    drawSpotSymbol(dl, z, 44, ctx.spotter->affiliation, false);
  }

  // Teammates: friendly unit symbol, a course line when moving, callsign.
  void drawTeam(ImDrawList& dl, const HudContext& ctx) {
    if (!ctx.team) return;
    const std::time_t now = std::time(nullptr);
    for (const Teammate& m : ctx.team->members()) {
      const bool stale = m.stale > 0 && now > m.stale;
      const ImU32 col = stale ? IM_COL32(150, 150, 150, 200) : affiliationColour(Affiliation::Friend);
      const ImVec2 at = geoToScreen(m.pos);
      if (m.course && m.speed > 0.3) {
        const double b = degToRad(static_cast<float>(*m.course));
        const ImVec2 to = geoToScreen(mercator::offsetMetres(m.pos, 60 * std::sin(b), 60 * std::cos(b)));
        dl.AddLine(at, to, col, 4);
      }
      drawSpotSymbol(dl, at, 40, Affiliation::Friend, !stale);
      dl.AddText(ctx.fonts.body, 28, {at.x + 28, at.y - 14}, col, m.callsign.c_str());
    }
  }

  // The drone: its camera footprint on the ground, a line to where the
  // crosshair lands, the air symbol, and its take-off point.
  void drawDrone(ImDrawList& dl, const HudContext& ctx) {
    if (!ctx.drone || !ctx.drone->telemetry()) return;
    const DroneTelemetry& t = *ctx.drone->telemetry();
    const ImU32 col = ctx.drone->live() ? affiliationColour(Affiliation::Friend) : IM_COL32(150, 150, 150, 200);
    if (t.alt > 0.5) {
      ImVec2 quad[4];
      const auto fp = droneFootprint(t);
      for (int i = 0; i < 4; ++i) quad[i] = geoToScreen(fp[i]);
      dl.AddConvexPolyFilled(quad, 4, (col & 0x00FFFFFF) | 0x30000000);
      dl.AddPolyline(quad, 4, col, ImDrawFlags_Closed, 3);
    }
    const ImVec2 at = geoToScreen(t.pos);
    if (const auto aim = ctx.drone->target()) dl.AddLine(at, geoToScreen(aim->pos), col, 3);
    if (t.home) {
      const ImVec2 h = geoToScreen(*t.home);
      dl.AddCircle(h, 16, col, 0, 3);
      dl.AddText(ctx.fonts.body, 26, {h.x - 7, h.y - 13}, col, "H");
    }
    drawAirSymbol(dl, at, 46, col);
    dl.AddText(ctx.fonts.body, 28, {at.x + 30, at.y - 14}, col, t.name.c_str());
  }

  void drawMarker(ImDrawList& dl) {
    if (!fix_.valid) return;
    const ImVec2 at = geoToScreen({fix_.latitude, fix_.longitude});
    if (fix_.accuracyMeters > 0) {
      const double mpp = mercator::metresPerPixel(fix_.latitude, zoom_) / kTileScale;
      const float r = static_cast<float>(fix_.accuracyMeters / mpp);
      if (r > 14) dl.AddCircleFilled(at, r, IM_COL32(90, 255, 180, 40), 48);
    }
    if (!heading_.valid) {
      dl.AddCircleFilled(at, 14, theme::kPrimary);
      return;
    }
    const float a = degToRad(heading_.trueDeg - rotation_);
    auto pt = [&](float fwd, float side) {
      return ImVec2{at.x + fwd * std::sin(a) + side * std::cos(a),
                    at.y - fwd * std::cos(a) + side * std::sin(a)};
    };
    dl.AddTriangleFilled(pt(34, 0), pt(-18, 20), pt(-18, -20), theme::kPrimary);
    dl.AddTriangle(pt(34, 0), pt(-18, 20), pt(-18, -20), IM_COL32(0, 0, 0, 200), 3.0f);
  }

  void drawOverlay(ImDrawList& dl, const HudContext& ctx) {
    const ImVec2 o = view_.origin, size = view_.size;
    const float m = theme::kMargin;
    if (!follow_ || !fix_.valid) {  // crosshair on the map centre
      const ImVec2 mid = view_.mid();
      dl.AddLine({mid.x - 22, mid.y}, {mid.x + 22, mid.y}, theme::kPrimary, theme::kLine);
      dl.AddLine({mid.x, mid.y - 22}, {mid.x, mid.y + 22}, theme::kPrimary, theme::kLine);
    }

    char buf[128];
    std::snprintf(buf, sizeof buf, "Z%d  %s  %s", zoom_,
                  !fix_.valid ? "NO FIX" : follow_ ? "FOLLOW" : "FREE",
                  headingUp_ ? "HDG UP" : "N UP");
    label(dl, ctx, {o.x + m, o.y + m}, fix_.valid ? theme::kPrimary : theme::kWarn, buf);
    if (ctx.nav && ctx.nav->state() == Navigator::State::Active) {
      std::snprintf(buf, sizeof buf, "%s TO GO", formatDistance(ctx.nav->remaining()).c_str());
      label(dl, ctx, {o.x + m, o.y + m + 46}, kRoute, buf);
    } else if (ctx.nav && ctx.nav->state() == Navigator::State::Arrived) {
      label(dl, ctx, {o.x + m, o.y + m + 46}, kRoute, "ARRIVED");
    }

    // North indicator, top right: points at true north.
    const ImVec2 nc{o.x + size.x - 50, o.y + 50};
    const float na = -degToRad(rotation_);
    const ImVec2 tip{nc.x + std::sin(na) * 30, nc.y - std::cos(na) * 30};
    dl.AddCircleFilled(nc, 38, IM_COL32(0, 0, 0, 150));
    dl.AddLine(nc, tip, theme::kWarn, 5);
    textCentered(dl, ctx.fonts.body, 30, {nc.x - std::sin(na) * 14, nc.y + std::cos(na) * 14},
                 theme::kPrimary, "N");

    // Scale bar, bottom left.
    const double mpp = mercator::metresPerPixel(centre_.lat, zoom_) / kTileScale;
    const float metres = niceScaleMetres(mpp, size.x * 0.25f);
    const float px = static_cast<float>(metres / mpp);
    const float y = o.y + size.y - m - 8;
    dl.AddLine({o.x + m, y}, {o.x + m + px, y}, theme::kPrimary, 4);
    dl.AddLine({o.x + m, y - 12}, {o.x + m, y}, theme::kPrimary, 4);
    dl.AddLine({o.x + m + px, y - 12}, {o.x + m + px, y}, theme::kPrimary, 4);
    label(dl, ctx, {o.x + m + px + 12, y - 30}, theme::kPrimary, formatDistance(metres).c_str());

    // Provider attribution, bottom right: required by every tile licence.
    if (ctx.tiles) {
      const std::string attr = ctx.tiles->attribution();
      const float h = 26;
      const ImVec2 s = textSize(ctx.fonts.body, h, attr.c_str());
      const ImVec2 at{o.x + size.x - s.x - 12, o.y + size.y - s.y - 8};
      dl.AddRectFilled({at.x - 8, at.y - 4}, {at.x + s.x + 6, at.y + s.y + 4}, IM_COL32(0, 0, 0, 170));
      dl.AddText(ctx.fonts.body, h, at, IM_COL32(235, 235, 235, 255), attr.c_str());
    }
  }

  static void label(ImDrawList& dl, const HudContext& ctx, ImVec2 at, ImU32 col, const char* s) {
    const ImVec2 sz = textSize(ctx.fonts.body, theme::kBodySize, s);
    dl.AddRectFilled({at.x - 6, at.y - 2}, {at.x + sz.x + 6, at.y + sz.y + 2}, IM_COL32(0, 0, 0, 150));
    dl.AddText(ctx.fonts.body, theme::kBodySize, at, col, s);
  }

  LatLon centre_{};
  int zoom_ = kDefaultZoom;
  bool follow_ = true;
  bool pinned_ = false;  // centred by command: no automatic re-follow
  bool headingUp_ = true;
  float rotation_ = 0;   // degrees the map is turned (heading when heading-up)
  float sincePan_ = 0;
  float zoomHeld_ = 0;
  GeoFix fix_;
  HeadingFix heading_;
  View view_;
};

}  // namespace hud

HUD_REGISTER_APP(hud::MapApp)
