#include "format.hpp"

#include "dijkstra.hpp"

#include <string>

namespace route {

std::string format_vnd(long long vnd) {
  if (vnd == INF) return "\xE2\x88\x9E";

  std::string digits = std::to_string(vnd);
  const std::size_t first_digit = digits.front() == '-' ? 1 : 0;
  for (std::size_t position = digits.size(); position > first_digit + 3;
       position -= 3) {
    digits.insert(position - 3, 1, '.');
  }
  return digits;
}

}  // namespace route
