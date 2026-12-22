#include "dijkstra.hpp"

#include <algorithm>
#include <functional>
#include <queue>
#include <stdexcept>
#include <utility>

using namespace std;

namespace route {

DijkstraResult dijkstra(const Graph& g, int source, bool record_steps) {
  const int vertex_count = static_cast<int>(g.nodes.size());
  if (source < 0 || source >= vertex_count) {
    throw out_of_range("Dijkstra source is outside the graph");
  }

  DijkstraResult result;
  result.dist.assign(g.nodes.size(), INF);
  result.prev.assign(g.nodes.size(), -1);
  result.dist[static_cast<size_t>(source)] = 0;

  using QueueEntry = pair<long long, int>;
  priority_queue<QueueEntry, vector<QueueEntry>,
                      greater<QueueEntry>>
      queue;
  queue.push({0, source});

  while (!queue.empty()) {
    const auto [du, u] = queue.top();
    queue.pop();
    if (du != result.dist[static_cast<size_t>(u)]) continue;

    for (const auto& [v, weight] : g.adj[static_cast<size_t>(u)]) {
      if (weight > INF - du) continue;
      const long long candidate = du + weight;
      if (candidate < result.dist[static_cast<size_t>(v)]) {
        result.dist[static_cast<size_t>(v)] = candidate;
        result.prev[static_cast<size_t>(v)] = u;
        queue.push({candidate, v});
      }
    }
    if (record_steps) result.steps.push_back({u, result.dist, result.prev});
  }

  return result;
}

vector<int> trace_path(const vector<int>& prev, int source,
                            int target) {
  if (target == source) return {source};

  vector<int> path;
  int current = target;
  while (current != source) {
    if (current == -1) return {};
    path.push_back(current);
    current = prev[static_cast<size_t>(current)];
  }
  path.push_back(source);
  reverse(path.begin(), path.end());
  return path;
}

}  // namespace route
