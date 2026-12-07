#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace hud::net {

struct HttpRequest {
  std::string method = "GET";
  std::string url;
  std::string body;
  std::vector<std::string> headers;  // "Name: value"
  long timeoutSeconds = 10;
};

struct HttpResponse {
  long status = 0;  // 0: no response (network error)
  std::string body;
  bool ok() const { return status >= 200 && status < 300; }
};

// How code outside src/net makes requests. Injected so pure logic (tile
// store, route providers) never links curl and tests can fake responses.
using HttpFn = std::function<HttpResponse(const HttpRequest&)>;

// Blocking request through libcurl. Safe to call from several threads.
HttpResponse httpRequest(const HttpRequest& request, const std::string& userAgent);

// Convenience: GET returning the body on 2xx.
std::optional<std::string> httpGet(const HttpFn& http, const std::string& url);

// The URL without its query string, for logs: queries can carry API keys.
std::string redactUrl(const std::string& url);

}  // namespace hud::net
