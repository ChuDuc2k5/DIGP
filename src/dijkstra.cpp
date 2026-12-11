#include "dijkstra.hpp"

#include <algorithm>
#include <functional>
#include <queue>
#include <stdexcept>
#include <utility>

namespace route {

DijkstraResult dijkstra(const Graph& g, int source) {
  const int vertex_count = static_cast<int>(g.nodes.size());
  if (source < 0 || source >= vertex_count) {
    throw std::out_of_range("Dijkstra source is outside the graph");
  }

  DijkstraResult result;
  result.dist.assign(g.nodes.size(), INF);
  result.prev.assign(g.nodes.size(), -1);
  result.dist[static_cast<std::size_t>(source)] = 0;

  using QueueEntry = std::pair<long long, int>;
  std::priority_queue<QueueEntry, std::vector<QueueEntry>,
                      std::greater<QueueEntry>>
      queue;
  queue.push({0, source});

  while (!queue.empty()) {
    const auto [distance, u] = queue.top();
    queue.pop();
    if (distance != result.dist[static_cast<std::size_t>(u)]) continue;

    for (const auto& [v, weight] : g.adj[static_cast<std::size_t>(u)]) {
      const long long candidate = distance + weight;
      if (candidate < result.dist[static_cast<std::size_t>(v)]) {
        result.dist[static_cast<std::size_t>(v)] = candidate;
        result.prev[static_cast<std::size_t>(v)] = u;
        queue.push({candidate, v});
      }
    }
    result.steps.push_back({u, result.dist, result.prev});
  }

  return result;
}

std::vector<int> trace_path(const std::vector<int>& prev, int source,
                            int target) {
  if (target == source) return {source};

  std::vector<int> path;
  int current = target;
  while (current != source) {
    if (current == -1) return {};
    path.push_back(current);
    current = prev[static_cast<std::size_t>(current)];
  }
  path.push_back(source);
  std::reverse(path.begin(), path.end());
  return path;
}

}  // namespace route
