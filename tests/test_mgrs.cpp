#include <doctest/doctest.h>

#include "nav/mgrs.h"

using namespace hud;

// Reference grids from the Python "mgrs" package (precision 5).
TEST_CASE("toMgrs matches reference grids") {
  CHECK(toMgrs({38.8895, -77.0352}) == "18SUJ2348606483");
  CHECK(toMgrs({51.4778, -0.0015}) == "30UYC0821307224");
  CHECK(toMgrs({-33.8568, 151.2153}) == "56HLH3490052288");
  CHECK(toMgrs({0.0001, 0.0001}) == "31NAA6603200011");
  CHECK(toMgrs({64.1466, -21.9426}) == "27WVM5413813689");
  CHECK(toMgrs({-45.0, -70.0}) == "19GDL2118416563");
}

TEST_CASE("toMgrs applies the Norway and Svalbard zone exceptions") {
  CHECK(toMgrs({59.9, 10.7}) == "32VNM9510141495");
  CHECK(toMgrs({78.2232, 15.6267}) == "33XWG1427883355");
}

TEST_CASE("toMgrs truncates to lower precision and rejects polar latitudes") {
  CHECK(toMgrs({38.8895, -77.0352}, 3) == "18SUJ234064");
  CHECK(toMgrs({85, 0}).empty());
  CHECK(toMgrs({-81, 0}).empty());
}

TEST_CASE("formatMgrs spaces the grid") {
  CHECK(formatMgrs("18SUJ2348606483") == "18S UJ 23486 06483");
  CHECK(formatMgrs("18SUJ234064") == "18S UJ 234 064");
}

TEST_CASE("toDtg formats a UTC date-time group") {
  // 2026-12-07 15:30:00 UTC
  CHECK(toDtg(1796657400) == "071530ZDEC26");
}
