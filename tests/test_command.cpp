#include <doctest/doctest.h>

#include "core/command.h"

using namespace hud;

TEST_CASE("parse splits verb and args, lower-cases the verb") {
  auto c = parseCommand("  OPEN  map   main ");
  REQUIRE(c);
  CHECK(c->verb == "open");
  CHECK(c->args == std::vector<std::string>{"map", "main"});
}

TEST_CASE("blank lines are not commands") { CHECK_FALSE(parseCommand("   ").has_value()); }

TEST_CASE("rest joins free text") {
  auto c = parseCommand("app notes add buy more batteries");
  CHECK(c->rest(2) == "buy more batteries");
}

TEST_CASE("queue drains in order and empties") {
  CommandQueue q;
  q.push({"a", {}});
  q.push({"b", {}});
  auto out = q.drain();
  REQUIRE(out.size() == 2);
  CHECK(out[0].verb == "a");
  CHECK(q.drain().empty());
}
