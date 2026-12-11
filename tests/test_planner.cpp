#include "planner.hpp"
#include "test_framework.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace {

route::Graph figure_one() {
  return route::load_graph("data/fig1_nodes.csv", "data/fig1_edges.csv");
}

void check_plan(const route::Graph& graph, int source, int target,
                const std::vector<int>& via, long long expected_cost,
                const std::vector<int>& expected_path) {
  const std::optional<route::Itinerary> result =
      route::plan(graph, source, target, via);
  CHECK(result.has_value());
  CHECK_EQ(result->cost, expected_cost);
  CHECK(result->path == expected_path);
  CHECK_EQ(route::path_cost(graph, result->path), result->cost);
}

std::vector<route::Node> letter_nodes(int count) {
  std::vector<route::Node> nodes;
  for (int i = 0; i < count; ++i) {
    const std::string id(1, static_cast<char>('A' + i));
    nodes.push_back({id, id, 0.0, 0.0});
  }
  return nodes;
}

std::size_t factorial(std::size_t value) {
  std::size_t result = 1;
  for (std::size_t factor = 2; factor <= value; ++factor) result *= factor;
  return result;
}

void check_dataset_plan(const route::Graph& graph, const std::string& source,
                        const std::string& target,
                        const std::vector<std::string>& via_codes,
                        long long expected_cost) {
  std::vector<int> via;
  for (const std::string& code : via_codes) via.push_back(graph.idOf(code));

  const int source_id = graph.idOf(source);
  const int target_id = graph.idOf(target);
  const std::optional<route::Itinerary> result =
      route::plan(graph, source_id, target_id, via);
  CHECK(result.has_value());
  CHECK_EQ(result->cost, expected_cost);
  CHECK_EQ(route::path_cost(graph, result->path), result->cost);
  CHECK_EQ(result->path.front(), source_id);
  CHECK_EQ(result->path.back(), target_id);
  for (const int required : via) {
    CHECK(std::find(result->path.begin(), result->path.end(), required) !=
          result->path.end());
  }
}

}  // namespace

TEST_CASE("planner visits B and C in the cheapest order") {
  const route::Graph graph = figure_one();
  route::PlanTrace trace;
  const std::optional<route::Itinerary> result =
      route::plan(graph, graph.idOf("A"), graph.idOf("D"),
                  {graph.idOf("B"), graph.idOf("C")}, &trace);

  CHECK(result.has_value());
  CHECK_EQ(result->cost, 43000LL);
  CHECK(result->path == std::vector<int>({0, 2, 1, 3}));
  CHECK(result->order == std::vector<int>({0, 2, 1, 3}));
  CHECK(trace.sources == std::vector<int>({0, 1, 2}));
  CHECK_EQ(trace.runs.size(), static_cast<std::size_t>(3));
  CHECK_EQ(trace.permutations.size(), static_cast<std::size_t>(2));
  CHECK(trace.permutations[0].order == std::vector<int>({0, 1, 2, 3}));
  CHECK(trace.permutations[1].order == std::vector<int>({0, 2, 1, 3}));
  CHECK_EQ(trace.permutations[0].cost, 56000LL);
  CHECK_EQ(trace.permutations[1].cost, 43000LL);
}

TEST_CASE("planner handles no via point") {
  const route::Graph graph = figure_one();
  check_plan(graph, 0, 3, {}, 37000, {0, 2, 3});
}

TEST_CASE("planner handles one via point") {
  const route::Graph graph = figure_one();
  check_plan(graph, 0, 3, {1}, 42000, {0, 1, 3});
}

TEST_CASE("planner returns nullopt for an unreachable via point") {
  const route::Graph graph = route::load_graph(
      "data/fig1_isolated_nodes.csv", "data/fig1_edges.csv");
  CHECK(!route::plan(graph, 0, 3, {4}).has_value());
}

TEST_CASE("planner keeps the first shortest path on a diamond") {
  const route::Graph graph = route::make_graph(
      letter_nodes(4), {{"A", "B", 10000}, {"A", "C", 10000},
                        {"B", "D", 10000}, {"C", "D", 10000}});
  check_plan(graph, 0, 3, {}, 20000, {0, 1, 3});
}

TEST_CASE("planner preserves repeated vertices while stitching legs") {
  const route::Graph graph = route::make_graph(
      letter_nodes(4),
      {{"A", "B", 4000}, {"B", "C", 3000}, {"B", "D", 5000}});
  check_plan(graph, 0, 3, {2}, 15000, {0, 1, 2, 1, 3});
}

TEST_CASE("planner handles an identical source and target") {
  const route::Graph graph = figure_one();
  check_plan(graph, 0, 0, {}, 0, {0});
  check_plan(graph, 0, 0, {2}, 30000, {0, 2, 0});
}

TEST_CASE("planner normalises duplicate via endpoints before the limit") {
  const route::Graph graph = figure_one();
  check_plan(graph, 0, 3, {0, 2, 1, 2, 3}, 43000, {0, 2, 1, 3});
}

TEST_CASE("planner and graph reject invalid input") {
  const route::Graph graph = figure_one();
  CHECK_THROWS_AS(route::plan(graph, -1, 3, {}), route::PlanError);
  CHECK_THROWS_AS(route::plan(graph, 0, 4, {}), route::PlanError);
  CHECK_THROWS_AS(route::plan(graph, 0, 3, {4}), route::PlanError);
  CHECK_THROWS_AS(route::load_graph("data/fig1_nodes.csv",
                                   "data/invalid_negative_edges.csv"),
                  route::GraphError);
  CHECK_THROWS_AS(graph.idOf("X"), route::GraphError);
}

TEST_CASE("planner rejects more than five normalised via points") {
  const route::Graph graph = route::make_graph(
      letter_nodes(8), {{"A", "B", 1}, {"B", "C", 1}, {"C", "D", 1},
                        {"D", "E", 1}, {"E", "F", 1}, {"F", "G", 1},
                        {"G", "H", 1}});
  CHECK_THROWS_AS(route::plan(graph, 0, 7, {1, 2, 3, 4, 5, 6}),
                  route::PlanError);
}

TEST_CASE("planner accepts a zero-cost direct edge") {
  const route::Graph graph = route::make_graph(
      letter_nodes(4), {{"A", "B", 24000}, {"A", "C", 15000},
                        {"B", "C", 10000}, {"B", "D", 18000},
                        {"C", "D", 22000}, {"A", "D", 0}});
  check_plan(graph, 0, 3, {}, 0, {0, 3});
}

TEST_CASE("path_cost requires adjacency and uses the cheapest edge") {
  route::Graph graph;
  graph.nodes = letter_nodes(3);
  graph.adj = {{{1, 9000}, {1, 4000}}, {{0, 4000}, {2, 3000}}, {{1, 3000}}};
  CHECK_EQ(route::path_cost(graph, {0, 1, 2}), 7000LL);
  CHECK_EQ(route::path_cost(graph, {0, 2}), route::INF);
}

TEST_CASE("planner matches the Graph 7 progression") {
  const route::Graph graph =
      route::load_graph("data/graph7_nodes.csv", "data/graph7_edges.csv");
  const std::vector<long long> costs = {32000, 43000, 44000,
                                        55000, 65000, 65000};
  const std::vector<std::vector<int>> paths = {
      {0, 2, 5, 6},       {0, 1, 4, 5, 6},    {0, 2, 1, 4, 5, 6},
      {0, 2, 1, 3, 6},    {0, 2, 5, 4, 1, 3, 6},
      {0, 2, 5, 4, 1, 3, 6}};

  for (std::size_t count = 0; count <= 5; ++count) {
    std::vector<int> via;
    for (std::size_t i = 0; i < count; ++i)
      via.push_back(static_cast<int>(i + 1));
    route::PlanTrace trace;
    const std::optional<route::Itinerary> result =
        route::plan(graph, 0, 6, via, &trace);
    CHECK(result.has_value());
    CHECK_EQ(result->cost, costs[count]);
    CHECK(result->path == paths[count]);
    CHECK_EQ(trace.permutations.size(), factorial(count));
  }
}

TEST_CASE("planner matches independent dataset oracle costs") {
  const route::Graph graph = route::load_edges_only("data/dataset.csv");
  check_dataset_plan(graph, "DA", "BHH", {}, 31000);
  check_dataset_plan(graph, "DA", "BHH", {"SG", "NB"}, 76000);
  check_dataset_plan(graph, "DA", "NB", {"TT", "LT", "BQ"}, 107000);
  check_dataset_plan(graph, "DA", "BHH", {"NB", "LT", "CCL", "BQ", "AK"},
                     122000);
  check_dataset_plan(graph, "DA", "DA", {"NB", "TT"}, 101000);
  check_dataset_plan(graph, "DH", "TSN", {"TM", "CL", "AK", "LB", "AN"},
                     81000);
}
