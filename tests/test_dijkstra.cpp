#include "dijkstra.hpp"
#include "format.hpp"
#include "graph.hpp"
#include "test_framework.hpp"

#include <cstddef>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace std;

namespace {

route::Graph figure_one() {
  return route::load_graph("data/fig1_nodes.csv", "data/fig1_edges.csv");
}

long long edge_weight(const route::Graph& graph, int u, int v) {
  for (const auto& [neighbor, weight] :
       graph.adj[static_cast<size_t>(u)]) {
    if (neighbor == v) return weight;
  }
  return -1;
}

}  // namespace

TEST_CASE("Dijkstra reproduces Figure 1 from A with snapshots") {
  const route::DijkstraResult result = route::dijkstra(figure_one(), 0, true);

  CHECK(result.dist ==
        vector<long long>({0, 24000, 15000, 37000}));
  CHECK(result.prev == vector<int>({-1, 0, 0, 2}));
  CHECK_EQ(result.steps.size(), static_cast<size_t>(4));

  const vector<int> settled = {0, 2, 1, 3};
  const vector<vector<long long>> snapshots = {
      {0, 24000, 15000, route::INF},
      {0, 24000, 15000, 37000},
      {0, 24000, 15000, 37000},
      {0, 24000, 15000, 37000}};
  const vector<vector<int>> predecessor_snapshots = {
      {-1, 0, 0, -1}, {-1, 0, 0, 2}, {-1, 0, 0, 2}, {-1, 0, 0, 2}};
  for (size_t i = 0; i < result.steps.size(); ++i) {
    CHECK_EQ(result.steps[i].settled, settled[i]);
    CHECK(result.steps[i].dist == snapshots[i]);
    CHECK(result.steps[i].prev == predecessor_snapshots[i]);
  }
  CHECK(route::trace_path(result.prev, 0, 3) ==
        vector<int>({0, 2, 3}));
}

TEST_CASE("Dijkstra produces the Figure 1 distance matrix") {
  const route::Graph graph = figure_one();
  const vector<vector<long long>> expected = {
      {0, 24000, 15000, 37000},
      {24000, 0, 10000, 18000},
      {15000, 10000, 0, 22000},
      {37000, 18000, 22000, 0}};
  for (int source = 0; source < 4; ++source) {
    CHECK(route::dijkstra(graph, source).dist ==
          expected[static_cast<size_t>(source)]);
  }
}

TEST_CASE("Dijkstra omits snapshots unless requested") {
  const route::DijkstraResult result = route::dijkstra(figure_one(), 0);
  CHECK(result.steps.empty());
  CHECK(result.dist == vector<long long>({0, 24000, 15000, 37000}));
}

TEST_CASE("Dijkstra skips a relaxation that would exceed INF") {
  route::Graph graph;
  graph.nodes = {{"A", "A", 0, 0}, {"B", "B", 1, 1}};
  graph.adj = {{{1, route::INF + 1}}, {{0, route::INF + 1}}};
  const route::DijkstraResult result = route::dijkstra(graph, 0);
  CHECK_EQ(result.dist[1], route::INF);
}

TEST_CASE("Dijkstra leaves an isolated node unreachable") {
  const route::Graph graph = route::load_graph(
      "data/fig1_isolated_nodes.csv", "data/fig1_edges.csv");
  const route::DijkstraResult result = route::dijkstra(graph, 0);
  CHECK_EQ(result.dist[4], route::INF);
  CHECK(route::trace_path(result.prev, 0, 4).empty());
}

TEST_CASE("Dijkstra keeps the earlier predecessor on an equal-cost diamond") {
  const vector<route::Node> nodes = {
      {"A", "A", 0, 0}, {"B", "B", 0, 0},
      {"C", "C", 0, 0}, {"D", "D", 0, 0}};
  const route::Graph graph = route::make_graph(
      nodes, {{"A", "B", 10000}, {"A", "C", 10000},
              {"B", "D", 10000}, {"C", "D", 10000}});
  const route::DijkstraResult result = route::dijkstra(graph, 0);
  CHECK(route::trace_path(result.prev, 0, 3) ==
        vector<int>({0, 1, 3}));
}

TEST_CASE("Dijkstra accepts a zero-cost edge") {
  const route::Graph graph = route::make_graph(
      {{"A", "A", 0, 0}, {"D", "D", 0, 0}}, {{"A", "D", 0}});
  const route::DijkstraResult result = route::dijkstra(graph, 0);
  CHECK_EQ(result.dist[1], 0LL);
}

TEST_CASE("Dijkstra checks source bounds") {
  const route::Graph graph = figure_one();
  CHECK_THROWS_AS(route::dijkstra(graph, -1), out_of_range);
  CHECK_THROWS_AS(route::dijkstra(graph, 4), out_of_range);
}

TEST_CASE("Dijkstra satisfies shortest-path invariants on dataset") {
  const route::Graph graph = route::load_edges_only("data/dataset.csv");
  for (int source = 0; source < static_cast<int>(graph.nodes.size()); ++source) {
    const route::DijkstraResult result = route::dijkstra(graph, source);
    CHECK_EQ(result.dist[static_cast<size_t>(source)], 0LL);

    for (int u = 0; u < static_cast<int>(graph.nodes.size()); ++u) {
      if (result.dist[static_cast<size_t>(u)] == route::INF) continue;
      for (const auto& [v, weight] :
           graph.adj[static_cast<size_t>(u)]) {
        CHECK(result.dist[static_cast<size_t>(v)] <=
              result.dist[static_cast<size_t>(u)] + weight);
      }
    }

    for (int v = 0; v < static_cast<int>(graph.nodes.size()); ++v) {
      if (v == source || result.dist[static_cast<size_t>(v)] == route::INF)
        continue;
      const int predecessor = result.prev[static_cast<size_t>(v)];
      CHECK(predecessor >= 0);
      const long long weight = edge_weight(graph, predecessor, v);
      CHECK(weight >= 0);
      CHECK_EQ(result.dist[static_cast<size_t>(v)],
               result.dist[static_cast<size_t>(predecessor)] + weight);
    }
  }
}

TEST_CASE("format_vnd uses outline thousands separators") {
  CHECK_EQ(route::format_vnd(43000), string("43.000"));
  CHECK_EQ(route::format_vnd(0), string("0"));
  CHECK_EQ(route::format_vnd(1234567), string("1.234.567"));
  CHECK_EQ(route::format_vnd(route::INF), string("\xE2\x88\x9E"));
}
