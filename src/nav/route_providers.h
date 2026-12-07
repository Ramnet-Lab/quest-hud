#pragma once

#include <memory>
#include <string>

#include "nav/route.h"
#include "net/http.h"

namespace hud {

// Google Routes API (computeRoutes), walking. Needs a key with the Routes
// API enabled.
std::unique_ptr<RouteProvider> makeGoogleRoutes(net::HttpFn http, std::string apiKey);

// OSRM foot routing. Default server: routing.openstreetmap.de (FOSSGIS),
// free for light use with no key.
std::unique_ptr<RouteProvider> makeOsrmRoutes(
    net::HttpFn http,
    std::string baseUrl = "https://routing.openstreetmap.de/routed-foot/route/v1/foot");

}  // namespace hud
