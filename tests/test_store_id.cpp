#include "framework/nxtest.h"

#include "store/store_id.h"

TEST_CASE("store: a storefront id parses only whole unsigned decimals that "
          "fit its type") {
  u32 small = 7;
  CHECK(nxm::store::parse_id("480", small));
  CHECK(small == 480);
  CHECK(nxm::store::parse_id("4294967295", small));
  CHECK(small == 4294967295u);

  small = 7;
  CHECK_FALSE(nxm::store::parse_id("4294967296", small));
  CHECK_FALSE(nxm::store::parse_id("4294967297", small));
  CHECK_FALSE(nxm::store::parse_id("", small));
  CHECK_FALSE(nxm::store::parse_id("+1", small));
  CHECK_FALSE(nxm::store::parse_id("-1", small));
  CHECK_FALSE(nxm::store::parse_id(" 1", small));
  CHECK_FALSE(nxm::store::parse_id("1 ", small));
  CHECK_FALSE(nxm::store::parse_id("12a", small));
  CHECK_FALSE(nxm::store::parse_id("0x10", small));
  CHECK(small == 7);

  u64 large = 0;
  CHECK(nxm::store::parse_id("18446744073709551615", large));
  CHECK(large == 18446744073709551615ull);
  CHECK_FALSE(nxm::store::parse_id("18446744073709551616", large));
}
