#include <doctest/doctest.h>

#include "fake_app.h"

using namespace hud;

TEST_CASE("apps are sorted by order") {
  AppHost h = test::makeHost();
  CHECK(h.apps()[0]->id() == "a");
  CHECK(h.apps()[2]->id() == "cam");
}

TEST_CASE("one app per slot; reopening moves it between slots") {
  AppHost h = test::makeHost();
  CHECK(h.open("a", Placement::Main, false) == Placement::Main);
  CHECK(h.open("b", Placement::Pip, false) == Placement::Pip);
  CHECK(h.open("a", Placement::Pip, false) == Placement::Pip);  // a replaces b in PiP
  CHECK(h.main() == nullptr);
  CHECK(h.pip()->id() == "a");
  CHECK(h.placementOf(h.find("b")) == Placement::Hidden);
}

TEST_CASE("unknown app opens nowhere") {
  AppHost h = test::makeHost();
  CHECK(h.open("nope", Placement::Main, false) == Placement::Hidden);
}

TEST_CASE("while moving, main requests are downgraded unless the app allows it") {
  AppHost h = test::makeHost();
  CHECK(h.open("a", Placement::Main, true) == Placement::Pip);
  CHECK(h.open("cam", Placement::Main, true) == Placement::Main);
}

TEST_CASE("starting to move pushes the main app to PiP") {
  AppHost h = test::makeHost();
  h.open("a", Placement::Main, false);
  h.open("b", Placement::Pip, false);
  h.enforceSafety(true);
  CHECK(h.main() == nullptr);
  CHECK(h.pip()->id() == "a");
}

TEST_CASE("swap exchanges slots, but not into main while moving") {
  AppHost h = test::makeHost();
  h.open("a", Placement::Main, false);
  h.open("b", Placement::Pip, false);
  h.swap(false);
  CHECK(h.main()->id() == "b");
  CHECK(h.pip()->id() == "a");

  h.enforceSafety(true);  // b -> PiP, a hidden
  h.swap(true);
  CHECK(h.main() == nullptr);
}

TEST_CASE("closeTop closes main first, then PiP") {
  AppHost h = test::makeHost();
  h.open("a", Placement::Main, false);
  h.open("b", Placement::Pip, false);
  h.closeTop();
  CHECK(h.main() == nullptr);
  CHECK(h.pip() != nullptr);
  h.closeTop();
  CHECK(h.pip() == nullptr);
}
