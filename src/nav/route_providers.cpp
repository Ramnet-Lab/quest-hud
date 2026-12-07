#include "nav/route_providers.h"

#include <cstdio>
#include <nlohmann/json.hpp>

namespace hud {
namespace {

class GoogleRoutes final : public RouteProvider {
 public:
  GoogleRoutes(net::HttpFn http, std::string key) : http_(std::move(http)), key_(std::move(key)) {}
  std::string_view name() const override { return "GOOGLE"; }

  RouteResult compute(LatLon from, LatLon to) override {
    auto point = [](LatLon p) {
      return nlohmann::json{{"location", {{"latLng", {{"latitude", p.lat}, {"longitude", p.lon}}}}}};
    };
    const nlohmann::json body{{"origin", point(from)},
                              {"destination", point(to)},
                              {"travelMode", "WALK"},
                              {"units", "METRIC"},
                              {"languageCode", "en-US"}};
    net::HttpRequest req;
    req.method = "POST";
    req.url = "https://routes.googleapis.com/directions/v2:computeRoutes";
    req.body = body.dump();
    req.headers = {"Content-Type: application/json", "X-Goog-Api-Key: " + key_,
                   "X-Goog-FieldMask: routes.distanceMeters,routes.duration,"
                   "routes.polyline.encodedPolyline,routes.legs.steps.distanceMeters,"
                   "routes.legs.steps.navigationInstruction,routes.legs.steps.startLocation"};
    const net::HttpResponse res = http_(req);
    if (res.status == 0) return {std::nullopt, "no network"};
    return parseGoogleRoute(res.body);  // error bodies carry Google's message
  }

 private:
  net::HttpFn http_;
  std::string key_;
};

class OsrmRoutes final : public RouteProvider {
 public:
  OsrmRoutes(net::HttpFn http, std::string base) : http_(std::move(http)), base_(std::move(base)) {}
  std::string_view name() const override { return "OSRM"; }

  RouteResult compute(LatLon from, LatLon to) override {
    char coords[128];
    std::snprintf(coords, sizeof coords, "/%.6f,%.6f;%.6f,%.6f", from.lon, from.lat, to.lon, to.lat);
    net::HttpRequest req;
    req.url = base_ + coords + "?overview=full&steps=true&geometries=polyline";
    const net::HttpResponse res = http_(req);
    if (res.status == 0) return {std::nullopt, "no network"};
    return parseOsrmRoute(res.body);
  }

 private:
  net::HttpFn http_;
  std::string base_;
};

}  // namespace

std::unique_ptr<RouteProvider> makeGoogleRoutes(net::HttpFn http, std::string apiKey) {
  return std::make_unique<GoogleRoutes>(std::move(http), std::move(apiKey));
}

std::unique_ptr<RouteProvider> makeOsrmRoutes(net::HttpFn http, std::string baseUrl) {
  return std::make_unique<OsrmRoutes>(std::move(http), std::move(baseUrl));
}

}  // namespace hud
