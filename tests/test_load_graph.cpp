#include "graph.hpp"
#include "test_framework.hpp"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace std;

namespace {

void write_test_file(const string& path, const string& contents) {
  ofstream output(filesystem::u8path(path), ios::binary);
  if (!output) {
    throw test_framework::Failure("cannot create test file: " + path);
  }
  output << contents;
  if (!output) {
    throw test_framework::Failure("cannot write test file: " + path);
  }
}

size_t undirected_edge_count(const route::Graph& graph) {
  size_t directed_entries = 0;
  for (const auto& neighbors : graph.adj) {
    directed_entries += neighbors.size();
  }
  return directed_entries / 2;
}

}  // namespace

TEST_CASE("load_graph loads fig1 in deterministic node order") {
  const route::Graph graph =
      route::load_graph("data/fig1_nodes.csv", "data/fig1_edges.csv");

  CHECK_EQ(graph.nodes.size(), static_cast<size_t>(4));
  CHECK_EQ(graph.adj[0].size(), static_cast<size_t>(2));
  CHECK_EQ(graph.adj[1].size(), static_cast<size_t>(3));
  CHECK_EQ(graph.adj[2].size(), static_cast<size_t>(3));
  CHECK_EQ(graph.adj[3].size(), static_cast<size_t>(2));
  const vector<pair<int, long long>> expected_a = {
      {1, 24000}, {2, 15000}};
  const vector<pair<int, long long>> expected_c = {
      {0, 15000}, {1, 10000}, {3, 22000}};
  CHECK(graph.adj[0] == expected_a);
  CHECK(graph.adj[2] == expected_c);
}

TEST_CASE("load_graph preserves an isolated node") {
  const route::Graph graph = route::load_graph(
      "data/fig1_isolated_nodes.csv", "data/fig1_edges.csv");
  CHECK_EQ(graph.nodes.size(), static_cast<size_t>(5));
  CHECK(graph.adj[4].empty());
  CHECK_EQ(graph.nodes[4].id, string("E"));
}

TEST_CASE("load_graph rejects a negative cost") {
  CHECK_THROWS_AS(route::load_graph("data/fig1_nodes.csv",
                                   "data/invalid_negative_edges.csv"),
                  route::GraphError);
}

TEST_CASE("load_graph rejects an unknown node id") {
  write_test_file("build/unknown_edges.csv",
                  "u,v,cost_vnd\nA,X,1000\n");
  CHECK_THROWS_AS(
      route::load_graph("data/fig1_nodes.csv", "build/unknown_edges.csv"),
      route::GraphError);
}

TEST_CASE("load_graph rejects a self-loop") {
  write_test_file("build/self_loop_edges.csv",
                  "u,v,cost_vnd\nA,A,1000\n");
  CHECK_THROWS_AS(
      route::load_graph("data/fig1_nodes.csv", "build/self_loop_edges.csv"),
      route::GraphError);
}

TEST_CASE("make_graph keeps only the cheapest duplicate edge") {
  const vector<route::Node> nodes = {
      {"A", "A", 0.0, 0.0}, {"B", "B", 1.0, 1.0}};
  const vector<tuple<string, string, long long>> edges = {
      {"A", "B", 9000}, {"B", "A", 4000}, {"A", "B", 7000}};
  const route::Graph graph = route::make_graph(nodes, edges);

  const vector<pair<int, long long>> expected_a = {{1, 4000}};
  const vector<pair<int, long long>> expected_b = {{0, 4000}};
  CHECK(graph.adj[0] == expected_a);
  CHECK(graph.adj[1] == expected_b);
}

TEST_CASE("make_graph rejects an edge cost above the supported limit") {
  const vector<route::Node> nodes = {
      {"A", "A", 0.0, 0.0}, {"B", "B", 1.0, 1.0}};
  CHECK_THROWS_AS(route::make_graph(
                      nodes, {{"A", "B", route::MAX_EDGE_COST_VND + 1}}),
                  route::GraphError);
  CHECK_THROWS_AS(route::make_graph(
                      nodes, {{"A", "B", numeric_limits<long long>::max()}}),
                  route::GraphError);
}

TEST_CASE("load_edges_only rejects an edge cost above the supported limit") {
  write_test_file("build/huge_edges.csv",
                  "u,v,cost_vnd\nA,B,1000000000001\n");
  CHECK_THROWS_AS(route::load_edges_only("build/huge_edges.csv"),
                  route::GraphError);

  write_test_file("build/huge_thousands_edges.csv",
                  "source,target,weight\nA,B,1000000001\n");
  CHECK_THROWS_AS(route::load_edges_only("build/huge_thousands_edges.csv"),
                  route::GraphError);
}

TEST_CASE("load_graph accepts a UTF-8 BOM and CRLF") {
  write_test_file("build/bom_nodes.csv",
                  "\xEF\xBB\xBFid,name,x,y\r\n"
                  "A,Điểm A,1.5,2.5\r\n"
                  "B,Điểm B,3.5,4.5\r\n\r\n");
  write_test_file("build/crlf_edges.csv",
                  "\xEF\xBB\xBFu,v,cost_vnd\r\nA,B,123\r\n");

  const route::Graph graph =
      route::load_graph("build/bom_nodes.csv", "build/crlf_edges.csv");
  CHECK_EQ(graph.nodes.size(), static_cast<size_t>(2));
  CHECK_EQ(graph.nodes[0].name, string("Điểm A"));
  const vector<pair<int, long long>> expected = {{1, 123}};
  CHECK(graph.adj[0] == expected);
}

TEST_CASE("load_edges_only opens a UTF-8 path") {
  const string path = "build/dữ_liệu_cạnh.csv";
  write_test_file(path, "u,v,cost_vnd\nA,B,1234\n");
  const route::Graph graph = route::load_edges_only(path);
  CHECK_EQ(graph.nodes.size(), static_cast<size_t>(2));
  CHECK_EQ(graph.adj[0][0].second, 1234LL);
}

TEST_CASE("load_graph loads graph7 with ten undirected edges") {
  const route::Graph graph =
      route::load_graph("data/graph7_nodes.csv", "data/graph7_edges.csv");
  CHECK_EQ(graph.nodes.size(), static_cast<size_t>(7));
  CHECK_EQ(undirected_edge_count(graph), static_cast<size_t>(10));
}
