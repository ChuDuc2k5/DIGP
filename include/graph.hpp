#pragma once

#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace std;

namespace route {

constexpr long long MAX_EDGE_COST_VND = 1'000'000'000'000LL;

struct Node {
  string id;
  string name;
  double x;
  double y;
};

struct GraphError : runtime_error {
  using runtime_error::runtime_error;
};

struct Graph {
  vector<Node> nodes;
  vector<vector<pair<int, long long>>> adj;
  unordered_map<string, int> index;

  int idOf(const string& code) const;
};

Graph load_graph(const string& nodes_csv, const string& edges_csv);

Graph load_edges_only(const string& edges_csv);

Graph make_graph(
    const vector<Node>& nodes,
    const vector<tuple<string, string, long long>>& edges);

}  // namespace route
