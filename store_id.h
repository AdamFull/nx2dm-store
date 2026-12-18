#pragma once

#include "core/foundation/core/foundation.h"
#include "core/foundation/strings/utf8_string.h"

#include <charconv>
#include <concepts>
#include <system_error>

namespace nxm::store {

/// Parses a storefront's numeric product or app id: decimal digits only, the
/// whole of @p text, and no larger than @p T holds.
template <std::unsigned_integral T>
[[nodiscard]] bool parse_id(const nx::string_view text, T &out) noexcept {
  const char *const end = text.data() + text.size();
  T value{};
  const auto [at, error] = std::from_chars(text.data(), end, value);
  if (error != std::errc{} || at != end)
    return false;
  out = value;
  return true;
}

} // namespace nxm::store
