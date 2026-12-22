#include "format.hpp"

#include "dijkstra.hpp"

#include <string>

using namespace std;

namespace route {

string format_vnd(long long vnd) {
  if (vnd == INF) return "\xE2\x88\x9E";

  string digits = to_string(vnd);
  const size_t first_digit = digits.front() == '-' ? 1 : 0;
  for (size_t position = digits.size(); position > first_digit + 3;
       position -= 3) {
    digits.insert(position - 3, 1, '.');
  }
  return digits;
}

}  // namespace route
