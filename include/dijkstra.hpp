#pragma once

#include "graph.hpp"

#include <limits>
#include <vector>

namespace route {

constexpr long long INF = std::numeric_limits<long long>::max() / 4;

struct DijkstraStep {
  int settled;
  std::vector<long long> dist;
  std::vector<int> prev;
};

struct DijkstraResult {
  std::vector<long long> dist;
  std::vector<int> prev;
  std::vector<DijkstraStep> steps;
};

DijkstraResult dijkstra(const Graph& g, int source);
std::vector<int> trace_path(const std::vector<int>& prev, int source,
                            int target);

}  // namespace route
