#pragma once

#include "graph.hpp"

#include <limits>
#include <vector>

using namespace std;

namespace route {

constexpr long long INF = numeric_limits<long long>::max() / 4;

struct DijkstraStep {
  int settled;
  vector<long long> dist;
  vector<int> prev;
};

struct DijkstraResult {
  vector<long long> dist;
  vector<int> prev;
  vector<DijkstraStep> steps;
};

DijkstraResult dijkstra(const Graph& g, int source, bool record_steps = false);
vector<int> trace_path(const vector<int>& prev, int source,
                            int target);

}  // namespace route
