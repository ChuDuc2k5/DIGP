#include "graph.hpp"
#include "layout.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <filesystem>
#include <limits>
#include <map>
#include <string>
#include <system_error>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace std;

namespace {

using Edge = tuple<string, string, long long>;
struct ParsedEdges {
  vector<Edge> edges;
  vector<string> node_ids;
};
enum class CostUnit { vnd, thousands_of_vnd };

string at_line(const string& filename, size_t line,
                    const string& message) {
  return filename + " dòng " + to_string(line) + ": " + message;
}

vector<string> split_csv_line(const string& line) {
  vector<string> fields;
  size_t begin = 0;
  while (true) {
    const size_t comma = line.find(',', begin);
    if (comma == string::npos) {
      fields.push_back(line.substr(begin));
      return fields;
    }
    fields.push_back(line.substr(begin, comma - begin));
    begin = comma + 1;
  }
}

void remove_trailing_cr(string& line) {
  if (!line.empty() && line.back() == '\r') line.pop_back();
}

ifstream open_csv(const string& filename) {
  ifstream input(filesystem::u8path(filename), ios::binary);
  if (!input) throw route::GraphError(filename + ": không mở được tệp");
  return input;
}

vector<string> read_header(ifstream& input,
                                     const string& filename) {
  string line;
  if (!getline(input, line))
    throw route::GraphError(at_line(filename, 1, "thiếu dòng tiêu đề"));
  remove_trailing_cr(line);
  if (line.size() >= 3 && static_cast<unsigned char>(line[0]) == 0xef &&
      static_cast<unsigned char>(line[1]) == 0xbb &&
      static_cast<unsigned char>(line[2]) == 0xbf)
    line.erase(0, 3);
  return split_csv_line(line);
}

void require_header(ifstream& input, const string& filename,
                    const vector<string>& expected) {
  if (read_header(input, filename) != expected)
    throw route::GraphError(at_line(filename, 1, "dòng tiêu đề không hợp lệ"));
}

double parse_double(const string& value, const string& filename,
                    size_t line, const char* column) {
  try {
    size_t parsed = 0;
    const double result = stod(value, &parsed);
    if (parsed != value.size() || !isfinite(result))
      throw route::GraphError(at_line(
          filename, line,
          string("giá trị ") + column + " không hợp lệ: " + value));
    return result;
  } catch (const route::GraphError&) {
    throw;
  } catch (const exception&) {
    throw route::GraphError(at_line(
        filename, line,
        string("giá trị ") + column + " không hợp lệ: " + value));
  }
}

long long parse_cost(const string& value, const string& filename,
                     size_t line) {
  if (value.empty())
    throw route::GraphError(at_line(filename, line, "chi phí bị trống"));
  long long cost = 0;
  const char* const begin = value.data();
  const char* const end = begin + value.size();
  const auto result = from_chars(begin, end, cost);
  if (result.ec == errc::result_out_of_range)
    throw route::GraphError(
        at_line(filename, line, "chi phí vượt quá giới hạn: " + value));
  if (result.ec != errc() || result.ptr != end)
    throw route::GraphError(
        at_line(filename, line, "chi phí không phải số nguyên: " + value));
  if (cost < 0)
    throw route::GraphError(
        at_line(filename, line, "chi phí âm (" + value + ")"));
  if (cost > route::MAX_EDGE_COST_VND)
    throw route::GraphError(at_line(
        filename, line, "chi phí vượt quá giới hạn " +
                            to_string(route::MAX_EDGE_COST_VND) + ": " + value));
  return cost;
}

ParsedEdges parse_edges(
    const string& filename,
    const unordered_map<string, size_t>* known_nodes) {
  ifstream input = open_csv(filename);
  const vector<string> header = read_header(input, filename);
  CostUnit unit;
  if (header == vector<string>{"u", "v", "cost_vnd"})
    unit = CostUnit::vnd;
  else if (header ==
           vector<string>{"source", "target", "weight"})
    unit = CostUnit::thousands_of_vnd;
  else
    throw route::GraphError(at_line(filename, 1, "dòng tiêu đề không hợp lệ"));

  ParsedEdges parsed;
  unordered_map<string, size_t> discovered;
  string line;
  size_t line_number = 1;
  while (getline(input, line)) {
    ++line_number;
    remove_trailing_cr(line);
    if (line.empty()) continue;
    const vector<string> fields = split_csv_line(line);
    if (fields.size() != 3)
      throw route::GraphError(
          at_line(filename, line_number, "số cột không đúng (cần 3 cột)"));
    for (size_t endpoint = 0; endpoint < 2; ++endpoint) {
      const string& id = fields[endpoint];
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
      if (cost > route::MAX_EDGE_COST_VND / 1000)
        throw route::GraphError(at_line(
            filename, line_number, "chi phí vượt quá giới hạn " +
                to_string(route::MAX_EDGE_COST_VND) + ": " + fields[2]));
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

int Graph::idOf(const string& code) const {
  const auto found = index.find(code);
  if (found == index.end())
    throw GraphError("mã địa điểm không tồn tại: " + code);
  return found->second;
}

Graph make_graph(const vector<Node>& nodes,
                 const vector<Edge>& edges) {
  Graph graph;
  graph.nodes = nodes;
  graph.adj.resize(nodes.size());
  for (size_t i = 0; i < nodes.size(); ++i) {
    const Node& node = nodes[i];
    if (node.id.empty()) throw GraphError("mã địa điểm bị trống");
    if (!isfinite(node.x) || !isfinite(node.y))
      throw GraphError("tọa độ không hợp lệ của địa điểm: " + node.id);
    if (!graph.index.emplace(node.id, static_cast<int>(i)).second)
      throw GraphError("mã địa điểm bị trùng: " + node.id);
  }

  map<pair<int, int>, long long> cheapest;
  for (const Edge& edge : edges) {
    const string& u = get<0>(edge);
    const string& v = get<1>(edge);
    const long long cost = get<2>(edge);
    const auto u_it = graph.index.find(u);
    const auto v_it = graph.index.find(v);
    if (u_it == graph.index.end())
      throw GraphError("mã địa điểm không tồn tại: " + u);
    if (v_it == graph.index.end())
      throw GraphError("mã địa điểm không tồn tại: " + v);
    if (u == v) throw GraphError("không cho phép cạnh tự nối: " + u);
    if (cost < 0)
      throw GraphError("chi phí âm (" + to_string(cost) + ")");
    if (cost > MAX_EDGE_COST_VND)
      throw GraphError("chi phí vượt quá giới hạn " +
                       to_string(MAX_EDGE_COST_VND) + ": " + to_string(cost));
    const pair<int, int> key = minmax(u_it->second, v_it->second);
    const auto found = cheapest.find(key);
    if (found == cheapest.end() || cost < found->second) cheapest[key] = cost;
  }
  for (const auto& item : cheapest) {
    const int u = item.first.first;
    const int v = item.first.second;
    graph.adj[static_cast<size_t>(u)].push_back({v, item.second});
    graph.adj[static_cast<size_t>(v)].push_back({u, item.second});
  }
  for (auto& neighbors : graph.adj)
    sort(neighbors.begin(), neighbors.end(),
              [](const auto& left, const auto& right) {
                return left.first < right.first;
              });
  return graph;
}

Graph load_graph(const string& nodes_csv, const string& edges_csv) {
  ifstream nodes_input = open_csv(nodes_csv);
  require_header(nodes_input, nodes_csv, {"id", "name", "x", "y"});
  vector<Node> nodes;
  unordered_map<string, size_t> node_lines;
  string line;
  size_t line_number = 1;
  while (getline(nodes_input, line)) {
    ++line_number;
    remove_trailing_cr(line);
    if (line.empty()) continue;
    const vector<string> fields = split_csv_line(line);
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

Graph load_edges_only(const string& edges_csv) {
  const ParsedEdges parsed = parse_edges(edges_csv, nullptr);
  vector<Node> nodes;
  nodes.reserve(parsed.node_ids.size());
  for (const string& id : parsed.node_ids)
    nodes.push_back({id, id, 0.0, 0.0});
  Graph graph = make_graph(nodes, parsed.edges);
  auto_layout(graph);
  return graph;
}

}  // namespace route
