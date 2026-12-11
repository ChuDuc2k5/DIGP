#pragma once

#include "dijkstra.hpp"

#include <optional>
#include <stdexcept>
#include <vector>

using namespace std;

namespace route {

struct PlanError : runtime_error {
  using runtime_error::runtime_error;
};

struct PermutationEval {
  vector<int> order;
  long long cost;
};

struct Itinerary {
  long long cost;
  vector<int> path;
  vector<int> order;
};

struct PlanTrace {
  vector<int> sources;
  vector<DijkstraResult> runs;
  vector<PermutationEval> permutations;
};

constexpr int MAX_VIA = 5;

long long path_cost(const Graph& g, const vector<int>& path);

optional<Itinerary> plan(const Graph& g, int s, int t,
                              vector<int> via,
                              PlanTrace* trace = nullptr);

}  // namespace route
