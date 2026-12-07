#pragma once

#include <memory>
#include <string>

#include "nav/tile_store.h"
#include "net/http.h"

namespace hud {

// Google Map Tiles API (2D roadmap). Creates a session with a dark,
// HUD-coloured style and returns a tile store bound to it, or null if the
// session could not be created. Google's terms shape the store: tiles are
// kept in memory only (no disk cache), never recoloured, and the map shows
// "Google Maps" plus the copyright the viewport API returns for the view.
std::unique_ptr<TileStore> makeGoogleTileStore(net::HttpFn http, const std::string& apiKey);

}  // namespace hud
