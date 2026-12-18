#pragma once

#include "core/foundation/core/foundation.h"
#include "core/foundation/strings/utf8_string.h"

#include <cmath>
#include <limits>
#include <optional>

namespace nxm::store {

/// The ids in a config's comma-separated @p list, blanks trimmed and empty
/// entries skipped.
[[nodiscard]] inline nx::vector<nx::string>
parse_id_list(const nx::string_view list) {
  nx::vector<nx::string> ids;
  usize start = 0;
  while (start <= list.size()) {
    usize end = list.find(',', start);
    if (end == nx::string_view::npos)
      end = list.size();
    nx::string_view id = list.substr(start, end - start);
    while (!id.empty() && (id.front() == ' ' || id.front() == '\t'))
      id.remove_prefix(1);
    while (!id.empty() && (id.back() == ' ' || id.back() == '\t'))
      id.remove_suffix(1);
    if (!id.empty())
      ids.emplace_back(id);
    start = end + 1;
  }
  return ids;
}

/// What a backend whose SDK aggregates stats sends to set one to @p value:
/// for a stat it sums, the rise from @p cached, the value last read or set;
/// otherwise @p value itself. None when @p value is not a whole number in
/// i32's range, or for a summed stat not read yet or one that would fall.
[[nodiscard]] inline std::optional<i32>
stat_ingest(const bool summed, const std::optional<f64> cached,
            const f64 value) noexcept {
  constexpr f64 LOW = static_cast<f64>(std::numeric_limits<i32>::min());
  constexpr f64 HIGH = static_cast<f64>(std::numeric_limits<i32>::max());
  if (!std::isfinite(value) || value != std::trunc(value) || value < LOW ||
      value > HIGH)
    return std::nullopt;
  if (!summed)
    return static_cast<i32>(value);
  if (!cached.has_value() || value < *cached)
    return std::nullopt;
  const f64 rise = value - *cached;
  if (rise > HIGH)
    return std::nullopt;
  return static_cast<i32>(rise);
}

} // namespace nxm::store
