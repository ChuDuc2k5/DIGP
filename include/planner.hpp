#pragma once

#include "dijkstra.hpp"

#include <optional>
#include <vector>

namespace route {

struct PermutationEval {
  std::vector<int> order;
  long long cost;
};

struct Itinerary {
  long long cost;
  std::vector<int> path;
  std::vector<int> order;
};

struct PlanTrace {
  std::vector<int> sources;
  std::vector<DijkstraResult> runs;
  std::vector<PermutationEval> permutations;
};

constexpr int MAX_VIA = 5;

std::optional<Itinerary> plan(const Graph& g, int s, int t,
                              std::vector<int> via,
                              PlanTrace* trace = nullptr);

}  // namespace route
