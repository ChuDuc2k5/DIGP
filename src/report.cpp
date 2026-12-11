#include "report.hpp"

#include "format.hpp"

#include <algorithm>
#include <iterator>
#include <ostream>
#include <sstream>
#include <string>
#include <vector>

namespace route {
namespace {

std::string node_code(const Graph& g, int vertex) {
  return g.nodes[static_cast<std::size_t>(vertex)].id;
}

std::string node_label(const Graph& g, int vertex) {
  const Node& node = g.nodes[static_cast<std::size_t>(vertex)];
  if (node.name.empty() || node.name == node.id) return node.id;
  return node.id + " (" + node.name + ")";
}

std::string thousands(long long value) {
  if (value == INF) return "∞";
  if (value % 1000 == 0) return std::to_string(value / 1000);
  return format_vnd(value) + " đ";
}

std::string join_nodes(const Graph& g, const std::vector<int>& vertices,
                       bool labels) {
  std::ostringstream result;
  for (std::size_t i = 0; i < vertices.size(); ++i) {
    if (i != 0) result << " → ";
    result << (labels ? node_label(g, vertices[i])
                      : node_code(g, vertices[i]));
  }
  return result.str();
}

void print_cell(std::ostream& os, const std::string& value,
                std::size_t width) {
  os << value;
  const std::size_t used = display_width(value);
  if (used < width) os << std::string(width - used, ' ');
}

std::vector<int> matrix_vertices(const PlanTrace& trace) {
  std::vector<int> vertices = trace.sources;
  if (!trace.permutations.empty() && !trace.permutations.front().order.empty()) {
    const int target = trace.permutations.front().order.back();
    if (std::find(vertices.begin(), vertices.end(), target) == vertices.end())
      vertices.push_back(target);
  }
  return vertices;
}

long long matrix_distance(const PlanTrace& trace, int row, int column) {
  if (row == column) return 0;
  for (std::size_t i = 0; i < trace.sources.size(); ++i) {
    if (trace.sources[i] == row)
      return trace.runs[i].dist[static_cast<std::size_t>(column)];
    if (trace.sources[i] == column)
      return trace.runs[i].dist[static_cast<std::size_t>(row)];
  }
  return INF;
}

}  // namespace

std::size_t display_width(const std::string& text) {
  std::size_t width = 0;
  for (const unsigned char byte : text) {
    if ((byte & 0xc0U) != 0x80U) ++width;
  }
  return width;
}

void print_itinerary(std::ostream& os, const Graph& g,
                     const Itinerary& itinerary) {
  os << "Lộ trình: " << join_nodes(g, itinerary.path, false) << '\n';
  bool has_names = false;
  for (const int vertex : itinerary.path) {
    const Node& node = g.nodes[static_cast<std::size_t>(vertex)];
    if (!node.name.empty() && node.name != node.id) has_names = true;
  }
  if (has_names)
    os << "Địa điểm: " << join_nodes(g, itinerary.path, true) << '\n';

  for (std::size_t i = 1; i < itinerary.path.size(); ++i) {
    const int from = itinerary.path[i - 1];
    const int to = itinerary.path[i];
    long long cost = INF;
    for (const auto& edge : g.adj[static_cast<std::size_t>(from)]) {
      if (edge.first == to) cost = std::min(cost, edge.second);
    }
    os << "  " << node_code(g, from) << " → " << node_code(g, to)
       << " : " << format_vnd(cost) << " đ\n";
  }
  os << "Tổng chi phí: " << format_vnd(itinerary.cost) << " đồng\n";
}

void print_dijkstra_table(std::ostream& os, const Graph& g,
                          const DijkstraResult& run, int source) {
  std::vector<int> columns;
  for (std::size_t vertex = 0; vertex < run.dist.size(); ++vertex) {
    bool finite = run.dist[vertex] != INF;
    for (const DijkstraStep& step : run.steps)
      finite = finite || step.dist[vertex] != INF;
    if (finite) columns.push_back(static_cast<int>(vertex));
  }

  std::vector<std::size_t> widths;
  widths.reserve(columns.size() + 2);
  widths.push_back(display_width("Chốt"));
  for (const int vertex : columns) {
    std::size_t width = display_width(node_code(g, vertex));
    for (const DijkstraStep& step : run.steps)
      width = std::max(width, display_width(
                                  thousands(step.dist[static_cast<std::size_t>(vertex)])));
    widths.push_back(width);
  }

  std::vector<std::string> explanations;
  std::vector<int> previous(g.nodes.size(), -1);
  std::size_t explanation_width = display_width("Diễn giải");
  for (const DijkstraStep& step : run.steps) {
    std::ostringstream explanation;
    bool first = true;
    for (std::size_t vertex = 0; vertex < step.prev.size(); ++vertex) {
      if (step.prev[vertex] != previous[vertex]) {
        if (!first) explanation << ", ";
        explanation << "prev[" << g.nodes[vertex].id << "]="
                    << g.nodes[static_cast<std::size_t>(step.prev[vertex])].id;
        first = false;
      }
    }
    explanations.push_back(explanation.str());
    explanation_width =
        std::max(explanation_width, display_width(explanations.back()));
    previous = step.prev;
  }
  widths.push_back(explanation_width);

  os << "Bảng 1 - Dijkstra từ " << node_label(g, source) << '\n';
  print_cell(os, "Chốt", widths[0]);
  for (std::size_t i = 0; i < columns.size(); ++i) {
    os << " | ";
    print_cell(os, node_code(g, columns[i]), widths[i + 1]);
  }
  os << " | ";
  print_cell(os, "Diễn giải", widths.back());
  os << '\n';

  for (std::size_t row = 0; row < run.steps.size(); ++row) {
    const DijkstraStep& step = run.steps[row];
    print_cell(os, node_code(g, step.settled), widths[0]);
    for (std::size_t i = 0; i < columns.size(); ++i) {
      os << " | ";
      print_cell(os,
                 thousands(step.dist[static_cast<std::size_t>(columns[i])]),
                 widths[i + 1]);
    }
    os << " | ";
    print_cell(os, explanations[row], widths.back());
    os << '\n';
  }
}

void print_distance_matrix(std::ostream& os, const Graph& g,
                           const PlanTrace& trace) {
  const std::vector<int> vertices = matrix_vertices(trace);
  std::vector<std::size_t> widths(vertices.size() + 1, 1);
  widths[0] = display_width("Nguồn");
  for (std::size_t column = 0; column < vertices.size(); ++column) {
    widths[column + 1] = display_width(node_code(g, vertices[column]));
    for (const int row : vertices)
      widths[column + 1] = std::max(
          widths[column + 1],
          display_width(thousands(matrix_distance(trace, row, vertices[column]))));
  }

  os << "Bảng 2 - Ma trận khoảng cách (nghìn đồng)\n";
  print_cell(os, "Nguồn", widths[0]);
  for (std::size_t i = 0; i < vertices.size(); ++i) {
    os << " | ";
    print_cell(os, node_code(g, vertices[i]), widths[i + 1]);
  }
  os << '\n';
  for (const int row : vertices) {
    print_cell(os, node_code(g, row), widths[0]);
    for (std::size_t column = 0; column < vertices.size(); ++column) {
      os << " | ";
      print_cell(os, thousands(matrix_distance(trace, row, vertices[column])),
                 widths[column + 1]);
    }
    os << '\n';
  }
}

void print_permutations(std::ostream& os, const Graph& g,
                        const PlanTrace& trace,
                        const std::vector<int>& best_order) {
  os << "Bảng 3 - Các hoán vị điểm ghé\n";
  os << "  Thứ tự | Chi phí\n";
  for (const PermutationEval& item : trace.permutations) {
    std::vector<int> via;
    if (item.order.size() > 2)
      via.assign(std::next(item.order.begin()), std::prev(item.order.end()));
    const bool winner = item.order == best_order;
    os << (winner ? "* " : "  ")
       << (via.empty() ? "(không có điểm ghé)" : join_nodes(g, via, false))
       << " | ";
    if (item.cost == INF)
      os << "không có đường";
    else
      os << format_vnd(item.cost) << " đồng";
    os << '\n';
  }
}

void print_graph_summary(std::ostream& os, const Graph& g) {
  std::size_t degree_sum = 0;
  for (const auto& neighbors : g.adj) degree_sum += neighbors.size();
  os << "Số địa điểm: " << g.nodes.size() << '\n'
     << "Số cạnh: " << degree_sum / 2 << '\n';
  for (std::size_t i = 0; i < g.nodes.size(); ++i)
    os << "  " << node_label(g, static_cast<int>(i))
       << " - bậc " << g.adj[i].size() << '\n';
}

}  // namespace route
