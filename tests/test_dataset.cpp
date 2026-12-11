#include "graph.hpp"
#include "layout.hpp"
#include "test_framework.hpp"

#include <cmath>
#include <cstddef>
#include <fstream>
#include <string>
#include <vector>

namespace {

std::size_t edge_count(const route::Graph& graph) {
  std::size_t total = 0;
  for (const auto& neighbors : graph.adj) total += neighbors.size();
  return total / 2;
}

void write_dataset_test_file(const std::string& path,
                             const std::string& contents) {
  std::ofstream output(path, std::ios::binary);
  if (!output) throw test_framework::Failure("cannot create test file: " + path);
  output << contents;
}

void check_finite_in_box(const route::Graph& graph) {
  for (const route::Node& node : graph.nodes) {
    CHECK(std::isfinite(node.x));
    CHECK(std::isfinite(node.y));
    CHECK(node.x >= 5.0);
    CHECK(node.x <= 95.0);
    CHECK(node.y >= 5.0);
    CHECK(node.y <= 95.0);
  }
}

}  // namespace

TEST_CASE("dataset loads all places and edges") {
  const route::Graph graph = route::load_edges_only("data/dataset.csv");
  CHECK_EQ(graph.nodes.size(), static_cast<std::size_t>(24));
  CHECK_EQ(edge_count(graph), static_cast<std::size_t>(53));
  CHECK_EQ(graph.nodes[0].id, std::string("DA"));
  CHECK_EQ(graph.nodes[0].name, std::string("DA"));

  const int da = graph.idOf("DA");
  const int dh = graph.idOf("DH");
  long long da_dh_cost = -1;
  for (const auto& edge : graph.adj[static_cast<std::size_t>(da)]) {
    if (edge.first == dh) da_dh_cost = edge.second;
  }
  CHECK_EQ(da_dh_cost, 7000LL);
  check_finite_in_box(graph);
}

TEST_CASE("auto_layout handles one node") {
  route::Graph graph = route::make_graph({{"A", "A", 0.0, 0.0}}, {});
  route::auto_layout(graph);
  check_finite_in_box(graph);
}

TEST_CASE("auto_layout handles two disconnected nodes") {
  route::Graph graph = route::make_graph(
      {{"A", "A", 0.0, 0.0}, {"B", "B", 0.0, 0.0}}, {});
  route::auto_layout(graph);
  check_finite_in_box(graph);
}

TEST_CASE("source target weight rejects a negative weight") {
  write_dataset_test_file("build/negative_weight.csv",
                          "source,target,weight\nA,B,-1\n");
  CHECK_THROWS_AS(route::load_edges_only("build/negative_weight.csv"),
                  route::GraphError);
}

TEST_CASE("load_graph accepts source target weight edges") {
  write_dataset_test_file("build/source_edges.csv",
                          "source,target,weight\nA,B,7\n");
  const route::Graph graph =
      route::load_graph("data/fig1_nodes.csv", "build/source_edges.csv");
  CHECK_EQ(graph.adj[0][0].second, 7000LL);
}
