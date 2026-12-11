#include "planner.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace route {

long long path_cost(const Graph& g, const std::vector<int>& path) {
  long long total = 0;
  const int vertex_count = static_cast<int>(g.nodes.size());

  for (std::size_t i = 1; i < path.size(); ++i) {
    const int u = path[i - 1];
    const int v = path[i];
    if (u < 0 || u >= vertex_count || v < 0 || v >= vertex_count ||
        static_cast<std::size_t>(u) >= g.adj.size())
      return INF;

    long long edge_cost = INF;
    for (const auto& [neighbor, cost] : g.adj[static_cast<std::size_t>(u)]) {
      if (neighbor == v && cost < edge_cost) edge_cost = cost;
    }
    if (edge_cost == INF || total >= INF || edge_cost > INF - total)
      return INF;
    total += edge_cost;
  }

  return total;
}

std::optional<Itinerary> plan(const Graph& g, int s, int t,
                              std::vector<int> via, PlanTrace* trace) {
  const int vertex_count = static_cast<int>(g.nodes.size());
  if (s < 0 || s >= vertex_count || t < 0 || t >= vertex_count)
    throw PlanError("mã địa điểm không hợp lệ");
  for (const int vertex : via) {
    if (vertex < 0 || vertex >= vertex_count)
      throw PlanError("mã địa điểm không hợp lệ");
  }

  via.erase(std::remove_if(via.begin(), via.end(),
                           [s, t](int vertex) {
                             return vertex == s || vertex == t;
                           }),
            via.end());
  std::sort(via.begin(), via.end());
  via.erase(std::unique(via.begin(), via.end()), via.end());
  if (via.size() > static_cast<std::size_t>(MAX_VIA))
    throw PlanError("quá 5 điểm ghé");

  std::vector<int> sources;
  sources.reserve(via.size() + 1);
  sources.push_back(s);
  sources.insert(sources.end(), via.begin(), via.end());

  std::vector<DijkstraResult> runs;
  runs.reserve(sources.size());
  for (const int source : sources) runs.push_back(dijkstra(g, source));

  if (trace != nullptr) {
    trace->sources = sources;
    trace->runs = runs;
    trace->permutations.clear();
  }

  std::vector<int> run_for_vertex(g.nodes.size(), -1);
  for (std::size_t i = 0; i < sources.size(); ++i)
    run_for_vertex[static_cast<std::size_t>(sources[i])] =
        static_cast<int>(i);

  long long best_cost = INF;
  std::vector<int> best_order;
  do {
    std::vector<int> order;
    order.reserve(via.size() + 2);
    order.push_back(s);
    order.insert(order.end(), via.begin(), via.end());
    order.push_back(t);

    long long cost = 0;
    for (std::size_t i = 1; i < order.size(); ++i) {
      const int from = order[i - 1];
      const int to = order[i];
      const int run_index = run_for_vertex[static_cast<std::size_t>(from)];
      const long long leg =
          runs[static_cast<std::size_t>(run_index)]
              .dist[static_cast<std::size_t>(to)];
      if (cost >= INF || leg >= INF || leg > INF - cost) {
        cost = INF;
        break;
      }
      cost += leg;
    }

    if (trace != nullptr) trace->permutations.push_back({order, cost});
    if (cost < best_cost) {
      best_cost = cost;
      best_order = std::move(order);
    }
  } while (std::next_permutation(via.begin(), via.end()));

  if (best_cost == INF) return std::nullopt;

  std::vector<int> path{best_order.front()};
  for (std::size_t i = 1; i < best_order.size(); ++i) {
    const int from = best_order[i - 1];
    const int to = best_order[i];
    const int run_index = run_for_vertex[static_cast<std::size_t>(from)];
    const std::vector<int> leg = trace_path(
        runs[static_cast<std::size_t>(run_index)].prev, from, to);
    path.insert(path.end(), std::next(leg.begin()), leg.end());
  }

  return Itinerary{best_cost, std::move(path), std::move(best_order)};
}

}  // namespace route
