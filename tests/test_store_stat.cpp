#include "framework/nxtest.h"

#include "store/store_stat.h"

TEST_CASE("store: a config's stat id list is split on commas and trimmed") {
  const nx::vector<nx::string> ids =
      nxm::store::parse_id_list(" kills,deaths ,, \tlaps\t,");
  REQUIRE(ids.size() == 3u);
  CHECK(ids[0] == "kills");
  CHECK(ids[1] == "deaths");
  CHECK(ids[2] == "laps");
  CHECK(nxm::store::parse_id_list("").empty());
  CHECK(nxm::store::parse_id_list(" , ").empty());
}

TEST_CASE("store: setting a summed stat sends its rise from the value last "
          "read; any other stat its value") {
  using nxm::store::stat_ingest;
  CHECK(stat_ingest(true, 3.0, 5.0) == 2);
  CHECK(stat_ingest(true, 5.0, 5.0) == 0);
  CHECK(stat_ingest(false, 3.0, 5.0) == 5);
  CHECK(stat_ingest(false, std::nullopt, -4.0) == -4);

  // A sum cannot be set before it is read, nor made to fall.
  CHECK_FALSE(stat_ingest(true, std::nullopt, 5.0).has_value());
  CHECK_FALSE(stat_ingest(true, 6.0, 5.0).has_value());

  // Only whole numbers an i32 holds.
  CHECK_FALSE(stat_ingest(false, std::nullopt, 1.5).has_value());
  CHECK_FALSE(stat_ingest(false, std::nullopt, 2147483648.0).has_value());
  CHECK_FALSE(stat_ingest(false, std::nullopt, std::nan("")).has_value());
  CHECK(stat_ingest(true, -2147483648.0, 2147483647.0) == std::nullopt);
}
