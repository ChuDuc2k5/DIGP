#pragma once

#include <stdexcept>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace route {

struct Node {
  std::string id;
  std::string name;
  double x;
  double y;
};

struct GraphError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct Graph {
  std::vector<Node> nodes;
  std::vector<std::vector<std::pair<int, long long>>> adj;
  std::unordered_map<std::string, int> index;

  int idOf(const std::string& code) const;
};

Graph load_graph(const std::string& nodes_csv, const std::string& edges_csv);

Graph load_edges_only(const std::string& edges_csv);

Graph make_graph(
    const std::vector<Node>& nodes,
    const std::vector<std::tuple<std::string, std::string, long long>>& edges);

}  // namespace route
