#if defined(_WIN32) && defined(DIGP_GRAPHICS)

#include "visual.hpp"

#include "format.hpp"
#include "graphics.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

using namespace std;

namespace route {
namespace {

constexpr int WINDOW_WIDTH = 1100;
constexpr int WINDOW_HEIGHT = 720;
constexpr int GRAPH_LEFT = 35;
constexpr int GRAPH_TOP = 45;
constexpr int GRAPH_RIGHT = 760;
constexpr int GRAPH_BOTTOM = 650;
constexpr int PANEL_LEFT = 790;
constexpr int NODE_RADIUS = 16;
constexpr int GRAPH_BACKGROUND = COLOR(250, 250, 250);

enum class LegendMode { none, dijkstra, route };

bool graphics_open = false;

bool hidden_mode() {
  const char* value = getenv("DIGP_GFX_HIDDEN");
  return value != nullptr && string(value) == "1";
}

int map_x(const Node& node) {
  return GRAPH_LEFT + static_cast<int>(lround(
                          node.x * (GRAPH_RIGHT - GRAPH_LEFT) / 100.0));
}

int map_y(const Node& node) {
  return GRAPH_TOP + static_cast<int>(lround(
                         node.y * (GRAPH_BOTTOM - GRAPH_TOP) / 100.0));
}

void text_at(int x, int y, const string& value) {
  outtextxy(x, y, const_cast<char*>(value.c_str()));
}

void reset_text() {
  settextstyle(DEFAULT_FONT, 0, 1);
  settextjustify(LEFT_TEXT, TOP_TEXT);
}

string short_cost(long long cost) {
  if (cost >= INF) return "∞";
  if (cost % 1000 == 0) return to_string(cost / 1000);
  return format_vnd(cost);
}

bool is_settled(const GraphHighlight& highlight, size_t index) {
  return index < highlight.settled.size() && highlight.settled[index];
}

bool is_frontier(const GraphHighlight& highlight, size_t index) {
  return index < highlight.dist.size() && highlight.dist[index] < INF &&
         !is_settled(highlight, index);
}

bool tree_edge(const GraphHighlight& highlight, int u, int v) {
  return (static_cast<size_t>(u) < highlight.prev.size() &&
          highlight.prev[static_cast<size_t>(u)] == v) ||
         (static_cast<size_t>(v) < highlight.prev.size() &&
          highlight.prev[static_cast<size_t>(v)] == u);
}

bool path_edge(const vector<int>& path, size_t edge_count, int u, int v) {
  const size_t limit = min(edge_count + 1, path.size());
  for (size_t i = 1; i < limit; ++i)
    if ((path[i - 1] == u && path[i] == v) ||
        (path[i - 1] == v && path[i] == u))
      return true;
  return false;
}

void draw_panel_frame(const string& title) {
  setfillstyle(SOLID_FILL, COLOR(245, 248, 252));
  bar(PANEL_LEFT, 0, WINDOW_WIDTH, WINDOW_HEIGHT);
  setcolor(COLOR(190, 198, 210));
  setlinestyle(SOLID_LINE, 0, 1);
  line(PANEL_LEFT, 0, PANEL_LEFT, WINDOW_HEIGHT);
  setcolor(COLOR(25, 55, 95));
  settextstyle(DEFAULT_FONT, 0, 2);
  text_at(PANEL_LEFT + 18, 18, title);
  reset_text();
}

void legend_dot(int& x, int y, int fill, const string& label,
                int outline = DARKGRAY) {
  setfillstyle(SOLID_FILL, fill);
  setcolor(outline);
  fillellipse(x, y + 7, 6, 6);
  setcolor(BLACK);
  text_at(x + 11, y, label);
  x += 27 + textwidth(const_cast<char*>(label.c_str()));
}

void draw_legend(LegendMode mode) {
  if (mode == LegendMode::none) return;
  const int y = 682;
  int x = 35;
  reset_text();
  if (mode == LegendMode::dijkstra) {
    legend_dot(x, y, LIGHTGREEN, "Đã chốt");
    legend_dot(x, y, YELLOW, "Biên");
    legend_dot(x, y, WHITE, "Chưa tới");
    setcolor(LIGHTBLUE);
    setlinestyle(SOLID_LINE, 0, 3);
    line(x, y + 7, x + 19, y + 7);
    setcolor(BLACK);
    text_at(x + 24, y, "Cây prev");
  } else {
    setcolor(RED);
    setlinestyle(SOLID_LINE, 0, 4);
    line(x, y + 7, x + 20, y + 7);
    setcolor(BLACK);
    text_at(x + 25, y, "Cạnh lộ trình");
    x += 130;
    legend_dot(x, y, WHITE, "Điểm bắt buộc", COLOR(255, 135, 0));
    legend_dot(x, y, LIGHTGREEN, "Bắt đầu", GREEN);
    legend_dot(x, y, LIGHTRED, "Đích", RED);
  }
  setlinestyle(SOLID_LINE, 0, 1);
}

void draw_edges(const Graph& graph, const GraphHighlight& highlight) {
  for (size_t u = 0; u < graph.adj.size(); ++u) {
    for (const auto& [v, weight] : graph.adj[u]) {
      (void)weight;
      if (v < 0 || static_cast<size_t>(v) <= u) continue;
      const bool tree = tree_edge(highlight, static_cast<int>(u), v);
      setcolor(tree ? LIGHTBLUE : COLOR(165, 170, 178));
      setlinestyle(SOLID_LINE, 0, tree ? 3 : 1);
      line(map_x(graph.nodes[u]), map_y(graph.nodes[u]),
           map_x(graph.nodes[static_cast<size_t>(v)]),
           map_y(graph.nodes[static_cast<size_t>(v)]));
    }
  }
  setlinestyle(SOLID_LINE, 0, 1);
}

void draw_route_edges(const Graph& graph, const vector<int>& path,
                      size_t edge_count) {
  setcolor(RED);
  setlinestyle(SOLID_LINE, 0, 4);
  const size_t limit = min(edge_count + 1, path.size());
  for (size_t i = 1; i < limit; ++i) {
    const Node& from = graph.nodes[static_cast<size_t>(path[i - 1])];
    const Node& to = graph.nodes[static_cast<size_t>(path[i])];
    line(map_x(from), map_y(from), map_x(to), map_y(to));
  }
  setlinestyle(SOLID_LINE, 0, 1);
}

void draw_nodes(const Graph& graph, const GraphHighlight& highlight) {
  for (size_t i = 0; i < graph.nodes.size(); ++i) {
    const Node& node = graph.nodes[i];
    int fill = WHITE;
    if (is_settled(highlight, i)) fill = LIGHTGREEN;
    else if (is_frontier(highlight, i)) fill = YELLOW;
    setfillstyle(SOLID_FILL, fill);
    setcolor(COLOR(45, 55, 70));
    setlinestyle(SOLID_LINE, 0, 2);
    fillellipse(map_x(node), map_y(node), NODE_RADIUS, NODE_RADIUS);
    setcolor(BLACK);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    text_at(map_x(node), map_y(node), node.id);
    if (!highlight.dist.empty()) {
      settextjustify(CENTER_TEXT, TOP_TEXT);
      setcolor(COLOR(35, 60, 110));
      const string distance = i < highlight.dist.size()
                                  ? short_cost(highlight.dist[i]) : "∞";
      text_at(map_x(node), map_y(node) + NODE_RADIUS + 3, distance);
    }
    reset_text();
  }
}

void draw_weight_labels(const Graph& graph, const vector<int>& route_path = {},
                        size_t route_edges = 0) {
  reset_text();
  settextjustify(CENTER_TEXT, CENTER_TEXT);
  for (size_t u = 0; u < graph.adj.size(); ++u) {
    for (const auto& [v, weight] : graph.adj[u]) {
      if (v < 0 || static_cast<size_t>(v) <= u) continue;
      const bool on_route = path_edge(route_path, route_edges,
                                      static_cast<int>(u), v);
      const string label = short_cost(weight);
      const int x = (map_x(graph.nodes[u]) +
                     map_x(graph.nodes[static_cast<size_t>(v)])) / 2;
      const int y = (map_y(graph.nodes[u]) +
                     map_y(graph.nodes[static_cast<size_t>(v)])) / 2;
      const int half_width = textwidth(const_cast<char*>(label.c_str())) / 2 + 5;
      setfillstyle(SOLID_FILL, GRAPH_BACKGROUND);
      setcolor(on_route ? LIGHTRED : COLOR(205, 210, 218));
      bar(x - half_width, y - 9, x + half_width, y + 9);
      rectangle(x - half_width, y - 9, x + half_width, y + 9);
      setcolor(on_route ? RED : COLOR(70, 75, 85));
      text_at(x, y, label);
      if (on_route) text_at(x + 1, y, label);
    }
  }
  reset_text();
}

void draw_tag(int x, int y, const string& label, int color) {
  reset_text();
  const int width = textwidth(const_cast<char*>(label.c_str())) + 12;
  x = max(GRAPH_LEFT, min(GRAPH_RIGHT - width, x));
  y = max(4, min(GRAPH_BOTTOM - 22, y));
  setfillstyle(SOLID_FILL, color == GREEN ? COLOR(220, 247, 226)
                                         : COLOR(255, 229, 229));
  setcolor(color);
  bar(x, y, x + width, y + 21);
  rectangle(x, y, x + width, y + 21);
  text_at(x + 6, y + 4, label);
}

void draw_order_marks(const Graph& graph, const Itinerary& itinerary) {
  for (size_t i = 0; i < itinerary.order.size(); ++i) {
    const Node& node = graph.nodes[static_cast<size_t>(itinerary.order[i])];
    if (i > 0 && i + 1 < itinerary.order.size()) {
      setcolor(COLOR(255, 135, 0));
      setlinestyle(SOLID_LINE, 0, 3);
      circle(map_x(node), map_y(node), NODE_RADIUS + 5);
    }
    setfillstyle(SOLID_FILL, RED);
    setcolor(RED);
    fillellipse(map_x(node) + 15, map_y(node) - 15, 9, 9);
    setcolor(WHITE);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    text_at(map_x(node) + 15, map_y(node) - 15, to_string(i + 1));
  }
  reset_text();
  if (itinerary.order.empty()) return;
  const Node& source = graph.nodes[static_cast<size_t>(itinerary.order.front())];
  const Node& target = graph.nodes[static_cast<size_t>(itinerary.order.back())];
  if (itinerary.order.front() == itinerary.order.back()) {
    draw_tag(map_x(source) - 55, map_y(source) - 49,
             "BẮT ĐẦU / ĐÍCH", RED);
  } else {
    draw_tag(map_x(source) - 40, map_y(source) - 49, "BẮT ĐẦU", GREEN);
    draw_tag(map_x(target) - 20, map_y(target) - 49, "ĐÍCH", RED);
  }
}

void draw_graph_layers(const Graph& graph, const GraphHighlight& highlight,
                       LegendMode legend, const vector<int>& route_path = {},
                       size_t route_edges = 0,
                       const Itinerary* itinerary = nullptr) {
  cleardevice();
  draw_edges(graph, highlight);
  if (!route_path.empty()) draw_route_edges(graph, route_path, route_edges);
  draw_nodes(graph, highlight);
  if (itinerary != nullptr) draw_order_marks(graph, *itinerary);
  draw_weight_labels(graph, route_path, route_edges);
  draw_legend(legend);
}

bool wait_step() {
  if (hidden_mode()) return true;
  while (true) {
    const int key = getch();
    if (key == 27) return false;
    if (key == ' ' || key == 13) return true;
  }
}

vector<int> matrix_vertices(const PlanTrace& trace) {
  if (!trace.permutations.empty()) return trace.permutations.front().order;
  return trace.sources;
}

long long matrix_distance(const PlanTrace& trace, int from, int to) {
  if (from == to) return 0;
  for (size_t i = 0; i < trace.sources.size(); ++i)
    if (trace.sources[i] == from && static_cast<size_t>(to) < trace.runs[i].dist.size())
      return trace.runs[i].dist[static_cast<size_t>(to)];
  for (size_t i = 0; i < trace.sources.size(); ++i)
    if (trace.sources[i] == to && static_cast<size_t>(from) < trace.runs[i].dist.size())
      return trace.runs[i].dist[static_cast<size_t>(from)];
  return INF;
}

void draw_permutation_page(const Graph& graph, const PlanTrace& trace,
                           const vector<int>& best, size_t page) {
  constexpr size_t items_per_page = 14;
  const size_t page_count = max<size_t>(1, (trace.permutations.size() +
                                            items_per_page - 1) /
                                           items_per_page);
  draw_graph_layers(graph, {}, LegendMode::none);
  draw_panel_frame("Các hoán vị");
  setcolor(DARKGRAY);
  text_at(PANEL_LEFT + 205, 22,
          to_string(page + 1) + "/" + to_string(page_count));
  int y = 58;
  const size_t end = min(trace.permutations.size(), (page + 1) * items_per_page);
  for (size_t i = page * items_per_page; i < end; ++i) {
    const PermutationEval& item = trace.permutations[i];
    const bool winner = item.order == best;
    if (winner) {
      setfillstyle(SOLID_FILL, COLOR(224, 247, 231));
      bar(PANEL_LEFT + 7, y - 3, WINDOW_WIDTH - 8, y + 36);
    }
    setcolor(winner ? COLOR(20, 135, 65) : COLOR(55, 65, 80));
    string description = winner ? "★ " : "  ";
    for (size_t j = 0; j < item.order.size(); ++j) {
      if (j != 0) description += " → ";
      description += graph.nodes[static_cast<size_t>(item.order[j])].id;
    }
    text_at(PANEL_LEFT + 12, y, description);
    text_at(PANEL_LEFT + 30, y + 18,
            item.cost >= INF ? "∞" : format_vnd(item.cost) + " đồng");
    y += 42;
  }
}

void draw_route_panel(const Graph& graph, const Itinerary& itinerary,
                      const vector<long long>& leg_costs) {
  draw_panel_frame("Lộ trình tốt nhất");
  reset_text();
  setcolor(COLOR(55, 65, 80));
  int y = 62;
  for (size_t i = 1; i < itinerary.order.size(); ++i) {
    const int from = itinerary.order[i - 1];
    const int to = itinerary.order[i];
    text_at(PANEL_LEFT + 18, y,
            to_string(i) + ". " + graph.nodes[static_cast<size_t>(from)].id +
                " → " + graph.nodes[static_cast<size_t>(to)].id + "  " +
                (i - 1 < leg_costs.size() ? format_vnd(leg_costs[i - 1]) : "?") +
                " đồng");
    y += 23;
  }
  y += 7;
  setcolor(COLOR(25, 55, 95));
  text_at(PANEL_LEFT + 18, y, "Dãy đỉnh đầy đủ:");
  y += 20;
  string line_text;
  for (const int vertex : itinerary.path) {
    const string token = (line_text.empty() ? "" : " → ") +
                         graph.nodes[static_cast<size_t>(vertex)].id;
    const string candidate = line_text + token;
    if (!line_text.empty() && textwidth(const_cast<char*>(candidate.c_str())) >
                                  WINDOW_WIDTH - PANEL_LEFT - 34) {
      text_at(PANEL_LEFT + 18, y, line_text);
      y += 19;
      line_text = graph.nodes[static_cast<size_t>(vertex)].id;
    } else {
      line_text = candidate;
    }
  }
  if (!line_text.empty()) {
    text_at(PANEL_LEFT + 18, y, line_text);
    y += 24;
  }
  setcolor(COLOR(55, 65, 80));
  text_at(PANEL_LEFT + 18, y, "Số cạnh: " +
      to_string(itinerary.path.empty() ? 0 : itinerary.path.size() - 1));
  y += 22;
  text_at(PANEL_LEFT + 18, y, "Đơn vị trên cạnh: nghìn đồng");
  setcolor(COLOR(180, 35, 35));
  settextstyle(DEFAULT_FONT, 0, 2);
  text_at(PANEL_LEFT + 18, min(y + 34, 640),
          "Tổng: " + format_vnd(itinerary.cost) + " đồng");
  reset_text();
}

vector<long long> route_leg_costs(const Graph& graph,
                                  const Itinerary& itinerary,
                                  vector<size_t>* ends = nullptr) {
  vector<long long> costs;
  size_t cursor = 0;
  const size_t edge_count = itinerary.path.empty() ? 0 : itinerary.path.size() - 1;
  for (size_t leg = 1; leg < itinerary.order.size(); ++leg) {
    size_t end = cursor;
    while (end < itinerary.path.size() &&
           itinerary.path[end] != itinerary.order[leg]) ++end;
    end = min(end, edge_count);
    vector<int> leg_path(itinerary.path.begin() + static_cast<ptrdiff_t>(cursor),
                         itinerary.path.begin() + static_cast<ptrdiff_t>(end + 1));
    costs.push_back(path_cost(graph, leg_path));
    if (ends != nullptr) ends->push_back(end);
    cursor = end;
  }
  return costs;
}

int picked_node(const Graph& graph, int x, int y) {
  int best = -1;
  double best_distance = NODE_RADIUS + 9.0;
  for (size_t i = 0; i < graph.nodes.size(); ++i) {
    const double distance = hypot(static_cast<double>(x - map_x(graph.nodes[i])),
                                  static_cast<double>(y - map_y(graph.nodes[i])));
    if (distance <= best_distance) {
      best = static_cast<int>(i);
      best_distance = distance;
    }
  }
  return best;
}

void draw_selection(const Graph& graph, int source, int target,
                    const vector<int>& via, const string& message) {
  draw_graph_layers(graph, {}, LegendMode::none);
  for (const int vertex : via) {
    setcolor(COLOR(255, 135, 0));
    setlinestyle(SOLID_LINE, 0, 3);
    circle(map_x(graph.nodes[static_cast<size_t>(vertex)]),
           map_y(graph.nodes[static_cast<size_t>(vertex)]), NODE_RADIUS + 5);
  }
  if (source >= 0)
    draw_tag(map_x(graph.nodes[static_cast<size_t>(source)]) - 40,
             map_y(graph.nodes[static_cast<size_t>(source)]) - 49,
             source == target ? "BẮT ĐẦU / ĐÍCH" : "BẮT ĐẦU",
             source == target ? RED : GREEN);
  if (target >= 0 && target != source)
    draw_tag(map_x(graph.nodes[static_cast<size_t>(target)]) - 20,
             map_y(graph.nodes[static_cast<size_t>(target)]) - 49,
             "ĐÍCH", RED);
  draw_panel_frame("Chọn lộ trình");
  setcolor(COLOR(55, 65, 80));
  text_at(PANEL_LEFT + 18, 62, "Nhấp trái vào một đỉnh:");
  text_at(PANEL_LEFT + 28, 86, "1) Chọn điểm bắt đầu");
  text_at(PANEL_LEFT + 28, 108, "2) Chọn điểm đích");
  text_at(PANEL_LEFT + 28, 130, "3) Bật/tắt tối đa 5 điểm ghé");
  text_at(PANEL_LEFT + 18, 166, "Enter: tính và minh họa");
  text_at(PANEL_LEFT + 18, 188, "R: đặt lại     Esc: đóng");
  setcolor(COLOR(25, 55, 95));
  text_at(PANEL_LEFT + 18, 232, "Bắt đầu: " +
      (source < 0 ? string("—") : graph.nodes[static_cast<size_t>(source)].id));
  text_at(PANEL_LEFT + 18, 256, "Đích: " +
      (target < 0 ? string("—") : graph.nodes[static_cast<size_t>(target)].id));
  string via_text = "Điểm ghé: ";
  if (via.empty()) via_text += "—";
  for (size_t i = 0; i < via.size(); ++i) {
    if (i != 0) via_text += ", ";
    via_text += graph.nodes[static_cast<size_t>(via[i])].id;
  }
  text_at(PANEL_LEFT + 18, 280, via_text);
  if (!message.empty()) {
    setcolor(COLOR(180, 35, 35));
    text_at(PANEL_LEFT + 18, 320, message);
  }
}

}  // namespace

void open_graphics(bool double_buffered) {
  if (graphics_open) return;
  initwindow(WINDOW_WIDTH, WINDOW_HEIGHT, "DIGP - Minh họa lộ trình", 80, 40,
             double_buffered, true);
  setbkcolor(GRAPH_BACKGROUND);
  graphics_open = true;
}

void close_graphics() {
  if (!graphics_open) return;
  closegraph();
  graphics_open = false;
}

void draw_graph(const Graph& graph, const GraphHighlight& highlight) {
  open_graphics();
  const LegendMode legend = highlight.dist.empty()
                                ? LegendMode::none : LegendMode::dijkstra;
  draw_graph_layers(graph, highlight, legend);
  draw_panel_frame("Thông tin");
  setcolor(COLOR(65, 70, 80));
  text_at(PANEL_LEFT + 18, 58, "Đơn vị trên cạnh: nghìn đồng");
}

bool animate_dijkstra(const Graph& graph, const DijkstraResult& run,
                      int source) {
  vector<bool> settled(graph.nodes.size(), false);
  vector<long long> previous(graph.nodes.size(), INF);
  if (source >= 0 && static_cast<size_t>(source) < previous.size())
    previous[static_cast<size_t>(source)] = 0;
  for (size_t step_index = 0; step_index < run.steps.size(); ++step_index) {
    const DijkstraStep& step = run.steps[step_index];
    if (step.settled >= 0 && static_cast<size_t>(step.settled) < settled.size())
      settled[static_cast<size_t>(step.settled)] = true;
    draw_graph_layers(graph, {settled, step.dist, step.prev},
                      LegendMode::dijkstra);
    const string settled_name = step.settled >= 0
        ? graph.nodes[static_cast<size_t>(step.settled)].id : "?";
    draw_panel_frame("Dijkstra");
    setcolor(COLOR(25, 55, 95));
    settextstyle(DEFAULT_FONT, 0, 2);
    text_at(PANEL_LEFT + 18, 58,
            "Bước " + to_string(step_index + 1) + ": chốt " + settled_name);
    reset_text();
    setcolor(COLOR(55, 65, 80));
    text_at(PANEL_LEFT + 18, 96, "Các cập nhật:");
    int y = 120;
    bool any = false;
    for (size_t i = 0; i < step.dist.size() && y < 650; ++i) {
      if (step.dist[i] < previous[i]) {
        text_at(PANEL_LEFT + 28, y,
                graph.nodes[i].id + " = " + short_cost(step.dist[i]));
        y += 21;
        any = true;
      }
    }
    if (!any) text_at(PANEL_LEFT + 28, y, "(không có)");
    setcolor(DARKGRAY);
    text_at(PANEL_LEFT + 18, 675, "Space/Enter: tiếp   Esc: bỏ qua");
    previous = step.dist;
    if (!wait_step()) return false;
  }
  return true;
}

bool show_distance_matrix(const Graph& graph, const PlanTrace& trace) {
  open_graphics();
  cleardevice();
  const vector<int> vertices = matrix_vertices(trace);
  const size_t count = vertices.size();
  setcolor(COLOR(25, 55, 95));
  settextstyle(DEFAULT_FONT, 0, 2);
  text_at(42, 28, "Bảng 2 - Ma trận khoảng cách");
  reset_text();
  setcolor(COLOR(70, 75, 85));
  text_at(44, 59, "Đơn vị: nghìn đồng");
  const int left = 80;
  const int top = 105;
  const int cell_width = min(120, 900 / static_cast<int>(max<size_t>(1, count + 1)));
  const int cell_height = min(58, 500 / static_cast<int>(max<size_t>(1, count + 1)));
  for (size_t row = 0; row <= count; ++row) {
    for (size_t column = 0; column <= count; ++column) {
      const int x1 = left + static_cast<int>(column) * cell_width;
      const int y1 = top + static_cast<int>(row) * cell_height;
      const bool header = row == 0 || column == 0;
      setfillstyle(SOLID_FILL, header ? COLOR(224, 234, 247) : WHITE);
      setcolor(COLOR(150, 165, 185));
      bar(x1, y1, x1 + cell_width, y1 + cell_height);
      rectangle(x1, y1, x1 + cell_width, y1 + cell_height);
      string value;
      if (row == 0 && column == 0) value = "Nguồn";
      else if (row == 0) value = graph.nodes[static_cast<size_t>(vertices[column - 1])].id;
      else if (column == 0) value = graph.nodes[static_cast<size_t>(vertices[row - 1])].id;
      else value = short_cost(matrix_distance(trace, vertices[row - 1],
                                               vertices[column - 1]));
      setcolor(header ? COLOR(25, 55, 95) : COLOR(55, 65, 80));
      settextjustify(CENTER_TEXT, CENTER_TEXT);
      text_at(x1 + cell_width / 2, y1 + cell_height / 2, value);
      reset_text();
    }
  }
  setcolor(DARKGRAY);
  text_at(42, 680, "Space/Enter: tiếp   Esc: bỏ qua");
  return hidden_mode() || wait_step();
}

bool show_permutations(const Graph& graph, const PlanTrace& trace,
                       const vector<int>& best) {
  constexpr size_t items_per_page = 14;
  const size_t pages = max<size_t>(1, (trace.permutations.size() +
                                       items_per_page - 1) / items_per_page);
  for (size_t page = 0; page < pages; ++page) {
    draw_permutation_page(graph, trace, best, page);
    if (!wait_step()) return false;
  }
  return true;
}

bool animate_route(const Graph& graph, const Itinerary& itinerary) {
  const size_t edges = itinerary.path.empty() ? 0 : itinerary.path.size() - 1;
  vector<size_t> leg_ends;
  const vector<long long> leg_costs = route_leg_costs(graph, itinerary, &leg_ends);
  if (leg_ends.empty()) leg_ends.push_back(edges);
  const size_t first = hidden_mode() ? leg_ends.size() - 1 : 0;
  for (size_t shown = first; shown < leg_ends.size(); ++shown) {
    draw_graph_layers(graph, {}, LegendMode::route, itinerary.path,
                      leg_ends[shown], &itinerary);
    draw_route_panel(graph, itinerary, leg_costs);
    if (hidden_mode()) break;
    if (shown + 1 < leg_ends.size()) delay(450);
  }
  return hidden_mode() || wait_step();
}

void draw_snapshot(const Graph& graph, const Itinerary& itinerary,
                   const PlanTrace& trace, SnapshotView view) {
  open_graphics();
  if (view == SnapshotView::route) {
    (void)animate_route(graph, itinerary);
  } else if (view == SnapshotView::dijkstra) {
    vector<bool> settled(graph.nodes.size(), false);
    GraphHighlight highlight;
    if (!trace.runs.empty() && !trace.runs.front().steps.empty()) {
      for (const DijkstraStep& step : trace.runs.front().steps)
        if (step.settled >= 0) settled[static_cast<size_t>(step.settled)] = true;
      const DijkstraStep& last = trace.runs.front().steps.back();
      highlight = {settled, last.dist, last.prev};
    }
    draw_graph_layers(graph, highlight, LegendMode::dijkstra);
    draw_panel_frame("Dijkstra - trạng thái cuối");
    setcolor(COLOR(55, 65, 80));
    text_at(PANEL_LEFT + 18, 62, "Nguồn: " +
      graph.nodes[static_cast<size_t>(itinerary.order.front())].id);
    text_at(PANEL_LEFT + 18, 88, "Mọi đỉnh đạt tới đã được chốt.");
  } else if (view == SnapshotView::perm) {
    draw_permutation_page(graph, trace, itinerary.order, 0);
  } else {
    (void)show_distance_matrix(graph, trace);
  }
}

void select_route_in_window(const Graph& graph) {
  open_graphics();
  int source = -1;
  int target = -1;
  vector<int> via;
  string message;
  draw_selection(graph, source, target, via, message);
  while (true) {
    if (ismouseclick(WM_LBUTTONDOWN)) {
      int x = -1;
      int y = -1;
      getmouseclick(WM_LBUTTONDOWN, x, y);
      const int vertex = picked_node(graph, x, y);
      if (vertex >= 0) {
        message.clear();
        if (source < 0) source = vertex;
        else if (target < 0) target = vertex;
        else if (vertex == source || vertex == target)
          message = "Điểm đầu/đích không thể là điểm ghé.";
        else {
          const auto found = find(via.begin(), via.end(), vertex);
          if (found != via.end()) via.erase(found);
          else if (via.size() >= static_cast<size_t>(MAX_VIA))
            message = "Chỉ được chọn tối đa 5 điểm ghé.";
          else via.push_back(vertex);
        }
        draw_selection(graph, source, target, via, message);
      }
    }
    if (kbhit()) {
      const int key = getch();
      if (key == 27) return;
      if (key == 'r' || key == 'R') {
        source = -1;
        target = -1;
        via.clear();
        message.clear();
        draw_selection(graph, source, target, via, message);
      } else if (key == 13) {
        if (source < 0 || target < 0) {
          message = "Hãy chọn đủ điểm bắt đầu và điểm đích.";
          draw_selection(graph, source, target, via, message);
        } else {
          PlanTrace trace;
          const optional<Itinerary> itinerary = plan(graph, source, target, via, &trace);
          if (!itinerary) {
            message = "Không có lộ trình phù hợp.";
          } else {
            bool continuing = true;
            for (size_t i = 0; i < trace.runs.size() && continuing; ++i)
              continuing = animate_dijkstra(graph, trace.runs[i], trace.sources[i]);
            if (continuing) continuing = show_distance_matrix(graph, trace);
            if (continuing)
              continuing = show_permutations(graph, trace, itinerary->order);
            if (continuing) continuing = animate_route(graph, *itinerary);
            if (!continuing) return;
            message = "Đã hoàn tất. Enter để chạy lại hoặc R để đặt lại.";
          }
          draw_selection(graph, source, target, via, message);
        }
      }
    }
    delay(15);
  }
}

void save_graphics(const string& filename) {
  writeimagefile(filename.c_str());
}

}  // namespace route

#endif
