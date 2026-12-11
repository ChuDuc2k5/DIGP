#include "graph.hpp"
#include "layout.hpp"
#include "test_framework.hpp"

#include <cmath>
#include <cstddef>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

namespace {

size_t edge_count(const route::Graph& graph) {
  size_t total = 0;
  for (const auto& neighbors : graph.adj) total += neighbors.size();
  return total / 2;
}

void write_dataset_test_file(const string& path,
                             const string& contents) {
  ofstream output(path, ios::binary);
  if (!output) throw test_framework::Failure("cannot create test file: " + path);
  output << contents;
}

void check_finite_in_box(const route::Graph& graph) {
  for (const route::Node& node : graph.nodes) {
    CHECK(isfinite(node.x));
    CHECK(isfinite(node.y));
    CHECK(node.x >= 5.0);
    CHECK(node.x <= 95.0);
    CHECK(node.y >= 5.0);
    CHECK(node.y <= 95.0);
  }
}

}  // namespace

TEST_CASE("dataset loads all places and edges") {
  const route::Graph graph = route::load_edges_only("data/dataset.csv");
  CHECK_EQ(graph.nodes.size(), static_cast<size_t>(24));
  CHECK_EQ(edge_count(graph), static_cast<size_t>(53));
  CHECK_EQ(graph.nodes[0].id, string("DA"));
  CHECK_EQ(graph.nodes[0].name, string("DA"));

  const int da = graph.idOf("DA");
  const int dh = graph.idOf("DH");
  long long da_dh_cost = -1;
  for (const auto& edge : graph.adj[static_cast<size_t>(da)]) {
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

TEST_CASE("auto_layout chooses no more crossings than its first seed") {
  route::Graph first = route::load_edges_only("data/dataset.csv");
  route::Graph chosen = first;
  route::auto_layout(first, 23110016, 1);
  route::auto_layout(chosen, 23110016, 8);
  CHECK(route::layout_crossing_count(chosen) <=
        route::layout_crossing_count(first));
}

TEST_CASE("figure 1 uses a non-crossing diamond") {
  const route::Graph graph =
      route::load_graph("data/fig1_nodes.csv", "data/fig1_edges.csv");
  CHECK_EQ(route::layout_crossing_count(graph), static_cast<size_t>(0));
  CHECK(graph.nodes[0].x < graph.nodes[1].x);
  CHECK_EQ(graph.nodes[1].x, graph.nodes[2].x);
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
