#include "dijkstra.hpp"

#include <stdexcept>

namespace route {

DijkstraResult dijkstra(const Graph&, int) {
  throw std::logic_error("not implemented");
}

std::vector<int> trace_path(const std::vector<int>&, int, int) {
  throw std::logic_error("not implemented");
}

}  // namespace route
