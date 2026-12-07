#pragma once

#include <string>

namespace quendor {

/// "Score: N   Moves: M". No maximum: the V3 header does not carry one.
[[nodiscard]] std::string format_score_moves(int score, unsigned moves);

/// "Time: " plus the clock text the status line already used.
[[nodiscard]] std::string format_time_status(const std::string& clock);

/// One status row of `cols` characters. The location is shortened first
/// (with an ellipsis when there is room for one). The right-hand labels are
/// kept whole until the row is narrower than the right-hand text itself;
/// only then is that text clipped from the left, so the moves or clock at
/// the end survive the longest.
[[nodiscard]] std::string compose_status_line(const std::string& location,
                                             const std::string& right, int cols);

}  // namespace quendor
