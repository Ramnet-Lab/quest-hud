#include <doctest/doctest.h>

#include "app/command_router.h"
#include "core/safety_governor.h"
#include "fake_app.h"
#include "hud/app_selector.h"

using namespace hud;

namespace {
struct Fixture {
  AppHost host = test::makeHost();
  AppSelector selector;
  SafetyGovernor safety;
  CommandRouter router{host, selector, safety};
  std::string run(const char* line) { return router.execute(*parseCommand(line)); }
};
}  // namespace

TEST_CASE("open defaults to pip and reports placement") {
  Fixture f;
  CHECK(f.run("open a") == "a opened in PIP");
  CHECK(f.run("open b main") == "b opened in MAIN");
  CHECK(f.run("list") == "a=PIP, b=MAIN, cam=HIDDEN");
}

TEST_CASE("errors are reported, not thrown") {
  Fixture f;
  CHECK(f.run("open zzz").rfind("error:", 0) == 0);
  CHECK(f.run("open a sideways").rfind("error:", 0) == 0);
  CHECK(f.run("frobnicate").rfind("error:", 0) == 0);
}

TEST_CASE("moving override locks the main view") {
  Fixture f;
  f.run("moving on");
  CHECK(f.run("open a main") == "a opened in PIP (main view locked while moving)");
  f.run("moving auto");
  CHECK(f.run("open a main") == "a opened in MAIN");
}

TEST_CASE("app commands route to the app") {
  Fixture f;
  CHECK(f.run("app a ping hello there") == "pong hello there");
  CHECK(f.run("app a bogus").rfind("error:", 0) == 0);
}

TEST_CASE("hide and menu toggle") {
  Fixture f;
  CHECK(f.run("hide") == "HUD hidden");
  CHECK(f.safety.hidden());
  CHECK(f.run("menu") == "selector open");
  CHECK(f.selector.isOpen());
}
