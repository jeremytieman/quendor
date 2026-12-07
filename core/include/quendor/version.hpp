#pragma once

namespace quendor {

/// Library version string for hosts and diagnostics.
[[nodiscard]] const char* version() noexcept;

/// V3 testing pause: hosts may run story versions 1–3 only.
[[nodiscard]] constexpr bool story_version_accepted(int version) noexcept {
  return version >= 1 && version <= 3;
}

}  // namespace quendor
