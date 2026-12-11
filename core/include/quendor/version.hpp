#pragma once

namespace quendor {

/// Library version string for hosts and diagnostics.
[[nodiscard]] const char* version() noexcept;

/// Hosts may run story versions 1–4. Later versions stay out until their stage.
[[nodiscard]] constexpr bool story_version_accepted(int version) noexcept {
  return version >= 1 && version <= 4;
}

}  // namespace quendor
