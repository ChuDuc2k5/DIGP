#pragma once

#include "dijkstra.hpp"

#include <optional>
#include <stdexcept>
#include <vector>

namespace route {

struct PlanError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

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

long long path_cost(const Graph& g, const std::vector<int>& path);

std::optional<Itinerary> plan(const Graph& g, int s, int t,
                              std::vector<int> via,
                              PlanTrace* trace = nullptr);

}  // namespace route
