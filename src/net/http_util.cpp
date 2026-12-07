#include "core/log.h"
#include "net/http.h"

namespace hud::net {

std::string redactUrl(const std::string& url) { return url.substr(0, url.find('?')); }

std::optional<std::string> httpGet(const HttpFn& http, const std::string& url) {
  HttpRequest req;
  req.url = url;
  HttpResponse res = http(req);
  if (res.ok()) return std::move(res.body);
  if (res.status) HUD_WARN("GET %s: HTTP %ld", redactUrl(url).c_str(), res.status);
  return std::nullopt;
}

}  // namespace hud::net
