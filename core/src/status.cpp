#include "quendor/status.hpp"

#include <cctype>
#include <cstdio>

namespace quendor {
namespace {

std::string fit_location(const std::string& left, int room) {
  if (room <= 0) {
    return {};
  }
  if (static_cast<int>(left.size()) <= room) {
    return left;
  }
  if (room <= 3) {
    return left.substr(0, static_cast<std::size_t>(room));
  }
  const int keep = room - 3;
  int brk = -1;
  for (int i = keep - 1; i >= 0; --i) {
    if (left[static_cast<std::size_t>(i)] == ' ') {
      brk = i;
      break;
    }
  }
  std::string out = (brk > 0) ? left.substr(0, static_cast<std::size_t>(brk))
                              : left.substr(0, static_cast<std::size_t>(keep));
  out += "...";
  if (static_cast<int>(out.size()) > room) {
    out.resize(static_cast<std::size_t>(room));
  }
  return out;
}

}  // namespace

std::string format_score_moves(int score, unsigned moves, std::optional<int> max_score) {
  char buf[80];
  if (max_score.has_value()) {
    std::snprintf(buf, sizeof(buf), "Score: %d/%d   Moves: %u", score, *max_score, moves);
  } else {
    std::snprintf(buf, sizeof(buf), "Score: %d   Moves: %u", score, moves);
  }
  return buf;
}

std::optional<int> parse_possible_score(const std::string& text) {
  std::string lower;
  lower.reserve(text.size());
  for (unsigned char ch : text) {
    lower.push_back(static_cast<char>(std::tolower(ch)));
  }
  auto number_after = [&](const char* phrase) -> std::optional<int> {
    const std::string key(phrase);
    const auto at = lower.find(key);
    if (at == std::string::npos) {
      return std::nullopt;
    }
    std::size_t i = at + key.size();
    while (i < lower.size() && lower[i] == ' ') {
      ++i;
    }
    if (i >= lower.size() || lower[i] < '0' || lower[i] > '9') {
      return std::nullopt;
    }
    int value = 0;
    while (i < lower.size() && lower[i] >= '0' && lower[i] <= '9') {
      value = value * 10 + (lower[i] - '0');
      ++i;
    }
    return value;
  };
  if (const auto out = number_after("out of a possible ")) {
    return out;
  }
  return number_after("of a possible ");
}

std::string format_time_status(const std::string& clock) { return "Time: " + clock; }

std::string compose_status_line(const std::string& location, const std::string& right, int cols) {
  if (cols < 1) {
    return {};
  }
  std::string shown = right;
  if (static_cast<int>(shown.size()) > cols) {
    // The place name is already out of room. Clip the right-hand text from
    // the left so "Moves:" / the clock at the end are the last thing lost.
    shown = shown.substr(shown.size() - static_cast<std::size_t>(cols));
  }
  std::string line(static_cast<std::size_t>(cols), ' ');
  const int rsz = static_cast<int>(shown.size());
  const int rpos = cols - rsz;
  for (int i = 0; i < rsz; ++i) {
    line[static_cast<std::size_t>(rpos + i)] = shown[static_cast<std::size_t>(i)];
  }
  int left_room = rpos;
  if (left_room > 0 && rsz > 0) {
    --left_room;
  }
  const std::string fitted = fit_location(location, left_room);
  for (int i = 0; i < static_cast<int>(fitted.size()) && i < cols; ++i) {
    line[static_cast<std::size_t>(i)] = fitted[static_cast<std::size_t>(i)];
  }
  return line;
}

}  // namespace quendor
