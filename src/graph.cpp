#include "graph.hpp"
#include "layout.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <limits>
#include <map>
#include <string>
#include <system_error>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

using Edge = std::tuple<std::string, std::string, long long>;
struct ParsedEdges {
  std::vector<Edge> edges;
  std::vector<std::string> node_ids;
};
enum class CostUnit { vnd, thousands_of_vnd };

std::string at_line(const std::string& filename, std::size_t line,
                    const std::string& message) {
  return filename + " dòng " + std::to_string(line) + ": " + message;
}

std::vector<std::string> split_csv_line(const std::string& line) {
  std::vector<std::string> fields;
  std::size_t begin = 0;
  while (true) {
    const std::size_t comma = line.find(',', begin);
    if (comma == std::string::npos) {
      fields.push_back(line.substr(begin));
      return fields;
    }
    fields.push_back(line.substr(begin, comma - begin));
    begin = comma + 1;
  }
}

void remove_trailing_cr(std::string& line) {
  if (!line.empty() && line.back() == '\r') line.pop_back();
}

std::ifstream open_csv(const std::string& filename) {
  std::ifstream input(filename, std::ios::binary);
  if (!input) throw route::GraphError(filename + ": không mở được tệp");
  return input;
}

std::vector<std::string> read_header(std::ifstream& input,
                                     const std::string& filename) {
  std::string line;
  if (!std::getline(input, line))
    throw route::GraphError(at_line(filename, 1, "thiếu dòng tiêu đề"));
  remove_trailing_cr(line);
  if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xef &&
      static_cast<unsigned char>(line[1]) == 0xbb &&
      static_cast<unsigned char>(line[2]) == 0xbf)
    line.erase(0, 3);
  return split_csv_line(line);
}

void require_header(std::ifstream& input, const std::string& filename,
                    const std::vector<std::string>& expected) {
  if (read_header(input, filename) != expected)
    throw route::GraphError(at_line(filename, 1, "dòng tiêu đề không hợp lệ"));
}

double parse_double(const std::string& value, const std::string& filename,
                    std::size_t line, const char* column) {
  try {
    std::size_t parsed = 0;
    const double result = std::stod(value, &parsed);
    if (parsed != value.size() || !std::isfinite(result))
      throw route::GraphError(at_line(
          filename, line,
          std::string("giá trị ") + column + " không hợp lệ: " + value));
    return result;
  } catch (const route::GraphError&) {
    throw;
  } catch (const std::exception&) {
    throw route::GraphError(at_line(
        filename, line,
        std::string("giá trị ") + column + " không hợp lệ: " + value));
  }
}

long long parse_cost(const std::string& value, const std::string& filename,
                     std::size_t line) {
  if (value.empty())
    throw route::GraphError(at_line(filename, line, "chi phí bị trống"));
  long long cost = 0;
  const char* const begin = value.data();
  const char* const end = begin + value.size();
  const auto result = std::from_chars(begin, end, cost);
  if (result.ec == std::errc::result_out_of_range)
    throw route::GraphError(
        at_line(filename, line, "chi phí vượt quá giới hạn: " + value));
  if (result.ec != std::errc() || result.ptr != end)
    throw route::GraphError(
        at_line(filename, line, "chi phí không phải số nguyên: " + value));
  if (cost < 0)
    throw route::GraphError(
        at_line(filename, line, "chi phí âm (" + value + ")"));
  return cost;
}

ParsedEdges parse_edges(
    const std::string& filename,
    const std::unordered_map<std::string, std::size_t>* known_nodes) {
  std::ifstream input = open_csv(filename);
  const std::vector<std::string> header = read_header(input, filename);
  CostUnit unit;
  if (header == std::vector<std::string>{"u", "v", "cost_vnd"})
    unit = CostUnit::vnd;
  else if (header ==
           std::vector<std::string>{"source", "target", "weight"})
    unit = CostUnit::thousands_of_vnd;
  else
    throw route::GraphError(at_line(filename, 1, "dòng tiêu đề không hợp lệ"));

  ParsedEdges parsed;
  std::unordered_map<std::string, std::size_t> discovered;
  std::string line;
  std::size_t line_number = 1;
  while (std::getline(input, line)) {
    ++line_number;
    remove_trailing_cr(line);
    if (line.empty()) continue;
    const std::vector<std::string> fields = split_csv_line(line);
    if (fields.size() != 3)
      throw route::GraphError(
          at_line(filename, line_number, "số cột không đúng (cần 3 cột)"));
    for (std::size_t endpoint = 0; endpoint < 2; ++endpoint) {
      const std::string& id = fields[endpoint];
      if (id.empty())
        throw route::GraphError(
            at_line(filename, line_number, "mã địa điểm bị trống"));
      if (known_nodes != nullptr) {
        if (known_nodes->find(id) == known_nodes->end())
          throw route::GraphError(at_line(
              filename, line_number, "mã địa điểm không tồn tại: " + id));
      } else if (discovered.emplace(id, discovered.size()).second) {
        parsed.node_ids.push_back(id);
      }
    }
    if (fields[0] == fields[1])
      throw route::GraphError(at_line(
          filename, line_number, "không cho phép cạnh tự nối: " + fields[0]));
    long long cost = parse_cost(fields[2], filename, line_number);
    if (unit == CostUnit::thousands_of_vnd) {
      if (cost > std::numeric_limits<long long>::max() / 1000)
        throw route::GraphError(at_line(
            filename, line_number, "chi phí vượt quá giới hạn: " + fields[2]));
      cost *= 1000;
    }
    parsed.edges.emplace_back(fields[0], fields[1], cost);
  }
  if (input.bad())
    throw route::GraphError(at_line(filename, line_number, "lỗi khi đọc tệp"));
  return parsed;
}

}  // namespace

namespace route {

int Graph::idOf(const std::string& code) const {
  const auto found = index.find(code);
  if (found == index.end()) throw GraphError("unknown node id: " + code);
  return found->second;
}

Graph make_graph(const std::vector<Node>& nodes,
                 const std::vector<Edge>& edges) {
  Graph graph;
  graph.nodes = nodes;
  graph.adj.resize(nodes.size());
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const Node& node = nodes[i];
    if (node.id.empty()) throw GraphError("mã địa điểm bị trống");
    if (!std::isfinite(node.x) || !std::isfinite(node.y))
      throw GraphError("tọa độ không hợp lệ của địa điểm: " + node.id);
    if (!graph.index.emplace(node.id, static_cast<int>(i)).second)
      throw GraphError("mã địa điểm bị trùng: " + node.id);
  }

  std::map<std::pair<int, int>, long long> cheapest;
  for (const Edge& edge : edges) {
    const std::string& u = std::get<0>(edge);
    const std::string& v = std::get<1>(edge);
    const long long cost = std::get<2>(edge);
    const auto u_it = graph.index.find(u);
    const auto v_it = graph.index.find(v);
    if (u_it == graph.index.end())
      throw GraphError("mã địa điểm không tồn tại: " + u);
    if (v_it == graph.index.end())
      throw GraphError("mã địa điểm không tồn tại: " + v);
    if (u == v) throw GraphError("không cho phép cạnh tự nối: " + u);
    if (cost < 0)
      throw GraphError("chi phí âm (" + std::to_string(cost) + ")");
    const std::pair<int, int> key = std::minmax(u_it->second, v_it->second);
    const auto found = cheapest.find(key);
    if (found == cheapest.end() || cost < found->second) cheapest[key] = cost;
  }
  for (const auto& item : cheapest) {
    const int u = item.first.first;
    const int v = item.first.second;
    graph.adj[static_cast<std::size_t>(u)].push_back({v, item.second});
    graph.adj[static_cast<std::size_t>(v)].push_back({u, item.second});
  }
  for (auto& neighbors : graph.adj)
    std::sort(neighbors.begin(), neighbors.end(),
              [](const auto& left, const auto& right) {
                return left.first < right.first;
              });
  return graph;
}

Graph load_graph(const std::string& nodes_csv, const std::string& edges_csv) {
  std::ifstream nodes_input = open_csv(nodes_csv);
  require_header(nodes_input, nodes_csv, {"id", "name", "x", "y"});
  std::vector<Node> nodes;
  std::unordered_map<std::string, std::size_t> node_lines;
  std::string line;
  std::size_t line_number = 1;
  while (std::getline(nodes_input, line)) {
    ++line_number;
    remove_trailing_cr(line);
    if (line.empty()) continue;
    const std::vector<std::string> fields = split_csv_line(line);
    if (fields.size() != 4)
      throw GraphError(
          at_line(nodes_csv, line_number, "số cột không đúng (cần 4 cột)"));
    if (fields[0].empty())
      throw GraphError(at_line(nodes_csv, line_number, "mã địa điểm bị trống"));
    if (!node_lines.emplace(fields[0], line_number).second)
      throw GraphError(at_line(
          nodes_csv, line_number, "mã địa điểm bị trùng: " + fields[0]));
    nodes.push_back({fields[0], fields[1],
                     parse_double(fields[2], nodes_csv, line_number, "x"),
                     parse_double(fields[3], nodes_csv, line_number, "y")});
  }
  if (nodes_input.bad())
    throw GraphError(at_line(nodes_csv, line_number, "lỗi khi đọc tệp"));
  const ParsedEdges parsed = parse_edges(edges_csv, &node_lines);
  return make_graph(nodes, parsed.edges);
}

Graph load_edges_only(const std::string& edges_csv) {
  const ParsedEdges parsed = parse_edges(edges_csv, nullptr);
  std::vector<Node> nodes;
  nodes.reserve(parsed.node_ids.size());
  for (const std::string& id : parsed.node_ids)
    nodes.push_back({id, id, 0.0, 0.0});
  Graph graph = make_graph(nodes, parsed.edges);
  auto_layout(graph);
  return graph;
}

}  // namespace route
