#if defined(_WIN32) && defined(DIGP_GRAPHICS)

#include "visual.hpp"

#include "format.hpp"
#include "graphics.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

namespace route {
namespace {

constexpr int WINDOW_WIDTH = 1100;
constexpr int WINDOW_HEIGHT = 720;
constexpr int GRAPH_LEFT = 32;
constexpr int GRAPH_TOP = 82;
constexpr int GRAPH_RIGHT = 748;
constexpr int GRAPH_BOTTOM = 638;
constexpr int PANEL_LEFT = 780;
constexpr int NODE_RADIUS = 18;
constexpr int GRAPH_BACKGROUND = COLOR(244, 246, 251);
constexpr int CARD = COLOR(255, 255, 255);
constexpr int SHADOW = COLOR(227, 232, 240);
constexpr int DIVIDER = COLOR(229, 233, 240);
constexpr int PRIMARY = COLOR(37, 99, 235);
constexpr int PRIMARY_TINT = COLOR(219, 234, 254);
constexpr int TEXT = COLOR(31, 41, 55);
constexpr int SECONDARY = COLOR(107, 114, 128);
constexpr int ROUTE_RED = COLOR(220, 38, 38);
constexpr int START_GREEN = COLOR(22, 163, 74);
constexpr int REQUIRED_AMBER = COLOR(245, 158, 11);
constexpr int FRONTIER = COLOR(250, 204, 21);
constexpr int SETTLED = COLOR(34, 197, 94);
constexpr int PREV_TREE = COLOR(99, 102, 241);

enum class LegendMode { none, dijkstra, route };

bool graphics_open = false;
double coordinate_min_x = 0.0;
double coordinate_max_x = 0.0;
double coordinate_min_y = 0.0;
double coordinate_max_y = 0.0;
bool costs_in_thousands = true;

bool hidden_mode() {
  const char* value = getenv("DIGP_GFX_HIDDEN");
  return value != nullptr && string(value) == "1";
}

void configure_graph_view(const Graph& graph) {
  if (graph.nodes.empty()) {
    coordinate_min_x = coordinate_max_x = 0.0;
    coordinate_min_y = coordinate_max_y = 0.0;
  } else {
    coordinate_min_x = coordinate_max_x = graph.nodes.front().x;
    coordinate_min_y = coordinate_max_y = graph.nodes.front().y;
    for (const Node& node : graph.nodes) {
      coordinate_min_x = min(coordinate_min_x, node.x);
      coordinate_max_x = max(coordinate_max_x, node.x);
      coordinate_min_y = min(coordinate_min_y, node.y);
      coordinate_max_y = max(coordinate_max_y, node.y);
    }
  }
  costs_in_thousands = true;
  for (const auto& neighbors : graph.adj)
    for (const auto& edge : neighbors)
      costs_in_thousands = costs_in_thousands && edge.second % 1000 == 0;
}

int map_coordinate(double value, double minimum, double maximum,
                   int low, int high) {
  if (maximum == minimum) return (low + high) / 2;
  return low + static_cast<int>(lround(
      (value - minimum) * (high - low) / (maximum - minimum)));
}

int map_x(const Node& node) {
  constexpr int margin = NODE_RADIUS + 12;
  return map_coordinate(node.x, coordinate_min_x, coordinate_max_x,
                        GRAPH_LEFT + margin, GRAPH_RIGHT - margin);
}

int map_y(const Node& node) {
  constexpr int margin = NODE_RADIUS + 12;
  return map_coordinate(node.y, coordinate_min_y, coordinate_max_y,
                        GRAPH_TOP + margin, GRAPH_BOTTOM - margin);
}

void text_at(int x, int y, const string& value) {
  outtextxy(x, y, const_cast<char*>(value.c_str()));
}

int measured_width(const string& value) {
  return textwidth(const_cast<char*>(value.c_str()));
}

int measured_height(const string& value = "Ag") {
  return textheight(const_cast<char*>(value.c_str()));
}

void erase_last_utf8(string& value) {
  if (value.empty()) return;
  size_t position = value.size() - 1;
  while (position > 0 &&
         (static_cast<unsigned char>(value[position]) & 0xc0) == 0x80)
    --position;
  value.erase(position);
}

string ellipsized(string value, int available) {
  if (measured_width(value) <= available) return value;
  const string suffix = "…";
  while (!value.empty() && measured_width(value + suffix) > available)
    erase_last_utf8(value);
  return value.empty() && measured_width(suffix) > available
      ? "" : value + suffix;
}

void fitted_text(int x, int y, int available, const string& value) {
  text_at(x, y, ellipsized(value, max(0, available)));
}

int draw_line(int x, int y, int available, const string& value, int gap = 3) {
  fitted_text(x, y, available, value);
  return y + measured_height(value) + gap;
}

void draw_columns(int left, int right, int y, const string& first,
                  const string& second) {
  const int second_width = measured_width(second);
  fitted_text(left, y, max(0, right - left - second_width - 10), first);
  settextjustify(RIGHT_TEXT, TOP_TEXT);
  text_at(right, y, ellipsized(second, right - left));
  settextjustify(LEFT_TEXT, TOP_TEXT);
}

void reset_text() {
  settextstyle(DEFAULT_FONT, 0, 1);
  settextjustify(LEFT_TEXT, TOP_TEXT);
}

void centered_text(int x, int y, const string& value) {
  const int width = textwidth(const_cast<char*>(value.c_str()));
  const int height = textheight(const_cast<char*>(value.c_str()));
  settextjustify(LEFT_TEXT, TOP_TEXT);
  text_at(x - width / 2, y - height / 2, value);
}

struct Rect {
  int left;
  int top;
  int right;
  int bottom;
};

void fitted_centered_text(const Rect& bounds, const string& value,
                          int font = SEMIBOLD_FONT, int max_size = 2) {
  int size = max_size;
  settextstyle(font, 0, size);
  while (size > 1 && textwidth(const_cast<char*>(value.c_str())) >
                         bounds.right - bounds.left - 20) {
    --size;
    settextstyle(font, 0, size);
  }
  centered_text((bounds.left + bounds.right) / 2,
                (bounds.top + bounds.bottom) / 2, value);
  reset_text();
}

void rounded_fill(const Rect& bounds, int fill, int outline, int radius = 12) {
  setfillstyle(SOLID_FILL, fill);
  setcolor(outline);
  setlinestyle(SOLID_LINE, 0, 1);
  fillroundrect(bounds.left, bounds.top, bounds.right, bounds.bottom, radius);
}

void shadow_card(const Rect& bounds, int radius = 12) {
  rounded_fill({bounds.left + 2, bounds.top + 3, bounds.right + 2,
                bounds.bottom + 3}, SHADOW, SHADOW, radius);
  rounded_fill(bounds, CARD, CARD, radius);
}

string short_cost(long long cost) {
  if (cost >= INF) return "∞";
  if (costs_in_thousands) return to_string(cost / 1000);
  return format_vnd(cost);
}

string edge_unit() {
  return costs_in_thousands ? "nghìn đồng" : "đồng";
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

bool rectangles_overlap(const Rect& a, const Rect& b) {
  return a.left <= b.right && a.right >= b.left &&
         a.top <= b.bottom && a.bottom >= b.top;
}

long long cross_product(int ax, int ay, int bx, int by, int cx, int cy) {
  return static_cast<long long>(bx - ax) * (cy - ay) -
         static_cast<long long>(by - ay) * (cx - ax);
}

bool segments_intersect(int ax, int ay, int bx, int by,
                        int cx, int cy, int dx, int dy) {
  if (max(ax, bx) < min(cx, dx) || max(cx, dx) < min(ax, bx) ||
      max(ay, by) < min(cy, dy) || max(cy, dy) < min(ay, by))
    return false;
  const long long c1 = cross_product(ax, ay, bx, by, cx, cy);
  const long long c2 = cross_product(ax, ay, bx, by, dx, dy);
  const long long c3 = cross_product(cx, cy, dx, dy, ax, ay);
  const long long c4 = cross_product(cx, cy, dx, dy, bx, by);
  return ((c1 <= 0 && c2 >= 0) || (c1 >= 0 && c2 <= 0)) &&
         ((c3 <= 0 && c4 >= 0) || (c3 >= 0 && c4 <= 0));
}

bool segment_intersects_rect(int x1, int y1, int x2, int y2,
                             const Rect& rect) {
  if ((x1 >= rect.left && x1 <= rect.right && y1 >= rect.top &&
       y1 <= rect.bottom) ||
      (x2 >= rect.left && x2 <= rect.right && y2 >= rect.top &&
       y2 <= rect.bottom))
    return true;
  return segments_intersect(x1, y1, x2, y2, rect.left, rect.top,
                            rect.right, rect.top) ||
         segments_intersect(x1, y1, x2, y2, rect.right, rect.top,
                            rect.right, rect.bottom) ||
         segments_intersect(x1, y1, x2, y2, rect.right, rect.bottom,
                            rect.left, rect.bottom) ||
         segments_intersect(x1, y1, x2, y2, rect.left, rect.bottom,
                            rect.left, rect.top);
}

Rect weight_label_rect(const Graph& graph, size_t u, int v,
                       long long weight) {
  const string label = short_cost(weight);
  const int x = (map_x(graph.nodes[u]) +
                 map_x(graph.nodes[static_cast<size_t>(v)])) / 2;
  const int y = (map_y(graph.nodes[u]) +
                 map_y(graph.nodes[static_cast<size_t>(v)])) / 2;
  const int half_width = textwidth(const_cast<char*>(label.c_str())) / 2 + 5;
  return {x - half_width, y - 9, x + half_width, y + 9};
}

void draw_panel_frame(const string& title) {
  shadow_card({PANEL_LEFT, 16, WINDOW_WIDTH - 16, WINDOW_HEIGHT - 16});
  setcliprect(PANEL_LEFT, 16, WINDOW_WIDTH - 16, WINDOW_HEIGHT - 16);
  setcolor(TEXT);
  settextstyle(SEMIBOLD_FONT, 0, 2);
  fitted_text(PANEL_LEFT + 18, 28, WINDOW_WIDTH - PANEL_LEFT - 52, title);
  reset_text();
}

void legend_dot(int& x, int y, int fill, const string& label,
                int outline = DARKGRAY) {
  const int width = textwidth(const_cast<char*>(label.c_str())) + 32;
  rounded_fill({x - 8, y - 4, x + width, y + 20}, CARD, DIVIDER, 12);
  setfillstyle(SOLID_FILL, fill);
  setcolor(outline);
  fillellipse(x, y + 7, 6, 6);
  setcolor(BLACK);
  text_at(x + 11, y, label);
  x += width + 8;
}

void draw_legend(LegendMode mode) {
  if (mode == LegendMode::none) return;
  const int y = 682;
  int x = 35;
  reset_text();
  if (mode == LegendMode::dijkstra) {
    legend_dot(x, y, SETTLED, "Đã chốt");
    legend_dot(x, y, FRONTIER, "Biên");
    legend_dot(x, y, WHITE, "Chưa tới");
    setcolor(PREV_TREE);
    setlinestyle(SOLID_LINE, 0, 3);
    line(x, y + 7, x + 19, y + 7);
    setcolor(BLACK);
    text_at(x + 24, y, "Cây prev");
  } else {
    setcolor(ROUTE_RED);
    setlinestyle(SOLID_LINE, 0, 4);
    line(x, y + 7, x + 20, y + 7);
    setcolor(BLACK);
    text_at(x + 25, y, "Cạnh lộ trình");
    x += 130;
    legend_dot(x, y, WHITE, "Điểm bắt buộc", REQUIRED_AMBER);
    legend_dot(x, y, START_GREEN, "Bắt đầu", START_GREEN);
    legend_dot(x, y, ROUTE_RED, "Đích", ROUTE_RED);
  }
  setlinestyle(SOLID_LINE, 0, 1);
}

void draw_edges(const Graph& graph, const GraphHighlight& highlight) {
  for (size_t u = 0; u < graph.adj.size(); ++u) {
    for (const auto& [v, weight] : graph.adj[u]) {
      (void)weight;
      if (v < 0 || static_cast<size_t>(v) <= u) continue;
      const bool tree = tree_edge(highlight, static_cast<int>(u), v);
      setcolor(tree ? PREV_TREE : COLOR(203, 213, 225));
      setlinestyle(SOLID_LINE, 0, tree ? 3 : 1);
      line(map_x(graph.nodes[u]), map_y(graph.nodes[u]),
           map_x(graph.nodes[static_cast<size_t>(v)]),
           map_y(graph.nodes[static_cast<size_t>(v)]));
    }
  }
  setlinestyle(SOLID_LINE, 0, 1);
}

void draw_route_edges(const Graph& graph, const vector<int>& path,
                      size_t edge_count, int width = 4) {
  setcolor(ROUTE_RED);
  setlinestyle(SOLID_LINE, 0, width);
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
    if (is_settled(highlight, i)) fill = SETTLED;
    else if (is_frontier(highlight, i)) fill = FRONTIER;
    setfillstyle(SOLID_FILL, fill);
    setcolor(COLOR(51, 65, 85));
    setlinestyle(SOLID_LINE, 0, 2);
    fillellipse(map_x(node), map_y(node), NODE_RADIUS, NODE_RADIUS);
    setcolor(TEXT);
    settextstyle(SEMIBOLD_FONT, 0, 1);
    centered_text(map_x(node), map_y(node), node.id);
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
      rounded_fill({x - half_width, y - 9, x + half_width, y + 9}, CARD,
                   COLOR(203, 213, 225), 8);
      setcolor(on_route ? ROUTE_RED : SECONDARY);
      text_at(x, y, label);
      if (on_route) text_at(x + 1, y, label);
    }
  }
  reset_text();
}

void draw_tag(const Graph& graph, int anchor, const string& label, int color) {
  reset_text();
  const int width = textwidth(const_cast<char*>(label.c_str())) + 12;
  constexpr int height = 21;
  constexpr int gap = 8;
  const int cx = map_x(graph.nodes[static_cast<size_t>(anchor)]);
  const int cy = map_y(graph.nodes[static_cast<size_t>(anchor)]);
  const int near_x = NODE_RADIUS + gap;
  const int near_y = NODE_RADIUS + gap;
  const vector<pair<int, int>> offsets = {
      {-width / 2, -near_y - height}, {-width / 2, near_y},
      {-near_x - width, -height / 2}, {near_x, -height / 2},
      {-near_x - width, -near_y - height}, {near_x, -near_y - height},
      {-near_x - width, near_y}, {near_x, near_y}};

  Rect best{};
  int best_score = numeric_limits<int>::max();
  for (const auto& [dx, dy] : offsets) {
    const int x = max(GRAPH_LEFT, min(GRAPH_RIGHT - width, cx + dx));
    const int y = max(4, min(GRAPH_BOTTOM - height, cy + dy));
    const Rect candidate{x, y, x + width, y + height};
    int score = 0;
    for (size_t i = 0; i < graph.nodes.size(); ++i) {
      if (static_cast<int>(i) == anchor) continue;
      const Node& node = graph.nodes[i];
      const int nx = map_x(node);
      const int ny = map_y(node);
      const Rect node_rect{nx - NODE_RADIUS, ny - NODE_RADIUS,
                           nx + NODE_RADIUS, ny + NODE_RADIUS};
      if (rectangles_overlap(candidate, node_rect)) ++score;
    }
    for (size_t u = 0; u < graph.adj.size(); ++u) {
      for (const auto& [v, weight] : graph.adj[u]) {
        if (v < 0 || static_cast<size_t>(v) <= u) continue;
        if (rectangles_overlap(candidate,
                               weight_label_rect(graph, u, v, weight)))
          ++score;
        if (segment_intersects_rect(map_x(graph.nodes[u]), map_y(graph.nodes[u]),
                                    map_x(graph.nodes[static_cast<size_t>(v)]),
                                    map_y(graph.nodes[static_cast<size_t>(v)]),
                                    candidate))
          ++score;
      }
    }
    if (score < best_score) {
      best_score = score;
      best = candidate;
    }
  }

  const int closest_x = max(best.left, min(best.right, cx));
  const int closest_y = max(best.top, min(best.bottom, cy));
  const double leader_dx = static_cast<double>(closest_x - cx);
  const double leader_dy = static_cast<double>(closest_y - cy);
  const double leader_length = hypot(leader_dx, leader_dy);
  if (leader_length > NODE_RADIUS + 2) {
    setcolor(color);
    setlinestyle(SOLID_LINE, 0, 1);
    line(cx + static_cast<int>(lround(NODE_RADIUS * leader_dx / leader_length)),
         cy + static_cast<int>(lround(NODE_RADIUS * leader_dy / leader_length)),
         closest_x, closest_y);
  }
  const bool start = color == GREEN;
  const int accent = start ? START_GREEN : ROUTE_RED;
  rounded_fill(best, start ? COLOR(220, 252, 231) : COLOR(254, 226, 226),
               accent, height / 2);
  setcolor(accent);
  fitted_centered_text(best, label, SEMIBOLD_FONT, 1);
}

void draw_order_marks(const Graph& graph, const Itinerary& itinerary) {
  for (size_t i = 0; i < itinerary.order.size(); ++i) {
    const Node& node = graph.nodes[static_cast<size_t>(itinerary.order[i])];
    const bool start = i == 0;
    const bool target = i + 1 == itinerary.order.size();
    if (start || target) {
      const int marker = start ? START_GREEN : ROUTE_RED;
      setfillstyle(SOLID_FILL, marker);
      setcolor(marker);
      setlinestyle(SOLID_LINE, 0, 2);
      fillellipse(map_x(node), map_y(node), NODE_RADIUS, NODE_RADIUS);
      setcolor(WHITE);
      settextstyle(SEMIBOLD_FONT, 0, 1);
      centered_text(map_x(node), map_y(node), node.id);
      reset_text();
    } else {
      setcolor(REQUIRED_AMBER);
      setlinestyle(SOLID_LINE, 0, 3);
      circle(map_x(node), map_y(node), NODE_RADIUS + 5);
    }
    setfillstyle(SOLID_FILL, ROUTE_RED);
    setcolor(ROUTE_RED);
    fillellipse(map_x(node) + 15, map_y(node) - 15, 9, 9);
    setcolor(WHITE);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    text_at(map_x(node) + 15, map_y(node) - 15, to_string(i + 1));
  }
  reset_text();
  if (itinerary.order.empty()) return;
  if (itinerary.order.front() == itinerary.order.back()) {
    draw_tag(graph, itinerary.order.front(), "BẮT ĐẦU / ĐÍCH", RED);
  } else {
    draw_tag(graph, itinerary.order.front(), "BẮT ĐẦU", GREEN);
    draw_tag(graph, itinerary.order.back(), "ĐÍCH", RED);
  }
}

void draw_graph_layers(const Graph& graph, const GraphHighlight& highlight,
                       LegendMode legend, const vector<int>& route_path = {},
                       size_t route_edges = 0,
                       const Itinerary* itinerary = nullptr,
                       int route_width = 4) {
  clearcliprect();
  configure_graph_view(graph);
  cleardevice();
  shadow_card({16, 16, PANEL_LEFT - 16, WINDOW_HEIGHT - 16});
  draw_edges(graph, highlight);
  if (!route_path.empty())
    draw_route_edges(graph, route_path, route_edges, route_width);
  draw_nodes(graph, highlight);
  draw_weight_labels(graph, route_path, route_edges);
  if (itinerary != nullptr) draw_order_marks(graph, *itinerary);
  draw_legend(legend);
}

bool wait_step(const function<void()>& redraw = {}) {
  if (gfx_window_closed()) return false;
  if (hidden_mode()) return true;
  while (true) {
    if (gfx_consume_resized() && redraw) redraw();
    if (kbhit()) {
      const int key = getch();
      if (key == 27) return false;
      if (key == ' ' || key == 13) return true;
    }
    delay(15);
  }
}

vector<int> matrix_vertices(const PlanTrace& trace) {
  vector<int> vertices = trace.sources;
  if (!trace.permutations.empty() && !trace.permutations.front().order.empty()) {
    const int target = trace.permutations.front().order.back();
    if (find(vertices.begin(), vertices.end(), target) == vertices.end())
      vertices.push_back(target);
  }
  return vertices;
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

const PermutationEval* best_permutation(const PlanTrace& trace,
                                        const vector<int>& best = {}) {
  const PermutationEval* result = nullptr;
  for (const PermutationEval& item : trace.permutations) {
    if (!best.empty() && item.order == best) return &item;
    if (result == nullptr || item.cost < result->cost) result = &item;
  }
  return result;
}

vector<int> stitched_route(const PlanTrace& trace, const vector<int>& order) {
  if (order.empty()) return {};
  vector<int> path{order.front()};
  for (size_t leg = 1; leg < order.size(); ++leg) {
    const auto source = find(trace.sources.begin(), trace.sources.end(),
                             order[leg - 1]);
    if (source == trace.sources.end()) return {};
    const size_t run_index = static_cast<size_t>(source - trace.sources.begin());
    if (trace.runs[run_index].dist[static_cast<size_t>(order[leg])] >= INF)
      return {};
    const vector<int> part = trace_path(trace.runs[run_index].prev,
                                        order[leg - 1], order[leg]);
    if (part.empty()) return {};
    path.insert(path.end(), next(part.begin()), part.end());
  }
  return path;
}

string permutation_sum(const Graph& graph, const PlanTrace& trace,
                       const PermutationEval& item) {
  configure_graph_view(graph);
  if (item.cost >= INF) return "không có đường";
  string result = "(";
  for (size_t i = 1; i < item.order.size(); ++i) {
    if (i != 1) result += " + ";
    result += short_cost(matrix_distance(trace, item.order[i - 1],
                                         item.order[i]));
  }
  result += ")";
  if (costs_in_thousands) result += " × 1.000";
  return result + " = " + format_vnd(item.cost) + " đồng";
}

void draw_permutation_page(const Graph& graph, const PlanTrace& trace,
                           const vector<int>& best, size_t page,
                           bool gui_layout = false) {
  constexpr size_t items_per_page = 12;
  const size_t page_count = max<size_t>(1, (trace.permutations.size() +
                                            items_per_page - 1) /
                                           items_per_page);
  const PermutationEval* winner = best_permutation(trace, best);
  const vector<int> route = winner == nullptr
                                ? vector<int>{}
                                : stitched_route(trace, winner->order);
  draw_graph_layers(graph, {}, LegendMode::none, route,
                    route.empty() ? 0 : route.size() - 1, nullptr, 2);
  draw_panel_frame("Các hoán vị");
  setcolor(DARKGRAY);
  text_at(PANEL_LEFT + 205, 22,
          to_string(page + 1) + "/" + to_string(page_count));
  int y = gui_layout ? 148 : 58;
  const size_t end = min(trace.permutations.size(), (page + 1) * items_per_page);
  for (size_t i = page * items_per_page; i < end; ++i) {
    const PermutationEval& item = trace.permutations[i];
    const bool winner = item.order == best;
    const string sum = winner ? permutation_sum(graph, trace, item) : "";
    const bool wrap_sum = winner &&
        textwidth(const_cast<char*>(sum.c_str())) > WINDOW_WIDTH - PANEL_LEFT - 30;
    if (winner) {
      setfillstyle(SOLID_FILL, COLOR(224, 247, 231));
      bar(PANEL_LEFT + 12, y - 3, WINDOW_WIDTH - 28,
          y + (wrap_sum ? 54 : 39));
    }
    setcolor(winner ? COLOR(20, 135, 65) : COLOR(55, 65, 80));
    string description = winner ? "★ " : "  ";
    for (size_t j = 0; j < item.order.size(); ++j) {
      if (j != 0) description += " → ";
      description += graph.nodes[static_cast<size_t>(item.order[j])].id;
    }
    fitted_text(PANEL_LEFT + 12, y, WINDOW_WIDTH - PANEL_LEFT - 36,
                description);
    fitted_text(PANEL_LEFT + 30, y + measured_height(description) + 1,
                WINDOW_WIDTH - PANEL_LEFT - 54,
                item.cost >= INF ? "không có đường"
                                 : format_vnd(item.cost) + " đồng");
    if (winner) {
      setcolor(COLOR(130, 45, 45));
      const size_t split = sum.find(") ×");
      if (wrap_sum && split != string::npos) {
        fitted_text(PANEL_LEFT + 18, y + 33, WINDOW_WIDTH - PANEL_LEFT - 42,
                    sum.substr(0, split + 1));
        fitted_text(PANEL_LEFT + 18, y + 48, WINDOW_WIDTH - PANEL_LEFT - 42,
                    sum.substr(split + 2));
      } else {
        fitted_text(PANEL_LEFT + 18, y + 33, WINDOW_WIDTH - PANEL_LEFT - 42,
                    sum);
      }
    }
    y += gui_layout ? (wrap_sum ? 58 : 43) : (wrap_sum ? 63 : 48);
  }
}

void draw_route_panel(const Graph& graph, const Itinerary& itinerary,
                      const vector<long long>& leg_costs,
                      int y_offset = 0) {
  draw_panel_frame("Lộ trình tốt nhất");
  reset_text();
  setcolor(COLOR(55, 65, 80));
  int y = 62 + y_offset;
  for (size_t i = 1; i < itinerary.order.size(); ++i) {
    const int from = itinerary.order[i - 1];
    const int to = itinerary.order[i];
    const string leg = to_string(i) + ". " +
        graph.nodes[static_cast<size_t>(from)].id + " → " +
        graph.nodes[static_cast<size_t>(to)].id;
    const string cost =
        (i - 1 < leg_costs.size() ? format_vnd(leg_costs[i - 1]) : "?") +
        " đồng";
    draw_columns(PANEL_LEFT + 18, WINDOW_WIDTH - 32, y, leg, cost);
    y += measured_height(leg) + 5;
  }
  y += 5;
  setcolor(COLOR(25, 55, 95));
  text_at(PANEL_LEFT + 18, y, "Dãy đỉnh đầy đủ:");
  y += measured_height("Dãy đỉnh đầy đủ:") + 4;
  string line_text;
  for (const int vertex : itinerary.path) {
    const string token = (line_text.empty() ? "" : " → ") +
                         graph.nodes[static_cast<size_t>(vertex)].id;
    const string candidate = line_text + token;
    if (!line_text.empty() && textwidth(const_cast<char*>(candidate.c_str())) >
                                  WINDOW_WIDTH - PANEL_LEFT - 50) {
      fitted_text(PANEL_LEFT + 18, y, WINDOW_WIDTH - PANEL_LEFT - 50,
                  line_text);
      y += measured_height(line_text) + 3;
      line_text = graph.nodes[static_cast<size_t>(vertex)].id;
    } else {
      line_text = candidate;
    }
  }
  if (!line_text.empty()) {
    fitted_text(PANEL_LEFT + 18, y, WINDOW_WIDTH - PANEL_LEFT - 50,
                line_text);
    y += measured_height(line_text) + 7;
  }
  setcolor(COLOR(55, 65, 80));
  y = draw_line(PANEL_LEFT + 18, y, WINDOW_WIDTH - PANEL_LEFT - 50,
                "Số cạnh: " + to_string(itinerary.path.empty()
                    ? 0 : itinerary.path.size() - 1), 5);
  y = draw_line(PANEL_LEFT + 18, y, WINDOW_WIDTH - PANEL_LEFT - 50,
                "Đơn vị trên cạnh: " + edge_unit(), 7);
  const int total_top = min(y + 16, 626);
  const Rect total_box{PANEL_LEFT + 14, total_top, WINDOW_WIDTH - 28,
                       total_top + 44};
  rounded_fill(total_box, PRIMARY_TINT, PRIMARY_TINT, 10);
  setcolor(COLOR(29, 78, 216));
  fitted_centered_text(total_box,
                       "Tổng: " + format_vnd(itinerary.cost) + " đồng");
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

void draw_dijkstra_panel(const Graph& graph, const DijkstraResult& run,
                         size_t step_index, const vector<long long>& previous,
                         bool final_state, int y_offset = 0) {
  if (run.steps.empty() || step_index >= run.steps.size()) return;
  const DijkstraStep& step = run.steps[step_index];
  const string settled_name = step.settled >= 0
      ? graph.nodes[static_cast<size_t>(step.settled)].id : "?";
  draw_panel_frame(final_state ? "Dijkstra - cuối" : "Dijkstra");
  setcolor(COLOR(25, 55, 95));
  settextstyle(DEFAULT_FONT, 0, 1);
  int y = draw_line(PANEL_LEFT + 12, 54 + y_offset,
                    WINDOW_WIDTH - PANEL_LEFT - 36,
                    "Bước " + to_string(step_index + 1) + "/" +
                        to_string(run.steps.size()) + ": chốt " + settled_name,
                    5);
  reset_text();

  setcolor(COLOR(55, 65, 80));
  y = draw_line(PANEL_LEFT + 12, y, WINDOW_WIDTH - PANEL_LEFT - 36,
                "Các cập nhật:", 3);
  bool any = false;
  for (size_t i = 0; i < step.dist.size(); ++i) {
    if (i >= previous.size() || step.dist[i] >= previous[i]) continue;
    const string old_value = i < previous.size() ? short_cost(previous[i]) : "∞";
    string update = graph.nodes[i].id + ": " + old_value + " → " +
                    short_cost(step.dist[i]) + ", prev = ";
    update += step.prev[i] < 0
        ? "—" : graph.nodes[static_cast<size_t>(step.prev[i])].id;
    y = draw_line(PANEL_LEFT + 18, y, WINDOW_WIDTH - PANEL_LEFT - 42,
                  update, 2);
    any = true;
  }
  if (!any) {
    y = draw_line(PANEL_LEFT + 18, y, WINDOW_WIDTH - PANEL_LEFT - 42,
                  "(không có)", 2);
  }

  y += 7;
  constexpr int table_left = PANEL_LEFT + 12;
  constexpr int vertex_x = table_left + 10;
  constexpr int dist_x = PANEL_LEFT + 134;
  constexpr int prev_x = PANEL_LEFT + 226;
  constexpr int table_right = WINDOW_WIDTH - 28;
  rounded_fill({table_left, y, table_right, y + 24}, PRIMARY_TINT,
               COLOR(191, 210, 235), 8);
  setcolor(COLOR(25, 55, 95));
  settextstyle(SEMIBOLD_FONT, 0, 1);
  text_at(vertex_x, y + 4, "Đỉnh");
  text_at(dist_x, y + 4, "dist");
  text_at(prev_x, y + 4, "prev");
  reset_text();
  y += 26;

  vector<bool> settled(step.dist.size(), false);
  size_t settled_order = 0;
  size_t table_row = 0;
  for (size_t order = 0; order <= step_index && order < run.steps.size();
       ++order) {
    const int vertex = run.steps[order].settled;
    if (vertex < 0 || static_cast<size_t>(vertex) >= step.dist.size() ||
        step.dist[static_cast<size_t>(vertex)] >= INF)
      continue;
    settled[static_cast<size_t>(vertex)] = true;
    ++settled_order;
    const int row_fill = vertex == step.settled
        ? COLOR(255, 244, 190)
        : table_row % 2 == 0 ? WHITE : COLOR(248, 250, 252);
    rounded_fill({table_left, y, table_right, y + 19}, row_fill, row_fill, 5);
    setcolor(vertex == step.settled ? COLOR(145, 85, 0)
                                    : COLOR(55, 65, 80));
    fitted_text(vertex_x, y + 2, dist_x - vertex_x - 8,
                to_string(settled_order) + ". " +
                    graph.nodes[static_cast<size_t>(vertex)].id);
    fitted_text(dist_x, y + 2, prev_x - dist_x - 8,
                short_cost(step.dist[static_cast<size_t>(vertex)]));
    const int predecessor = step.prev[static_cast<size_t>(vertex)];
    fitted_text(prev_x, y + 2, table_right - prev_x - 5,
                predecessor < 0
                    ? "—" : graph.nodes[static_cast<size_t>(predecessor)].id);
    y += 20;
    ++table_row;
  }
  for (size_t vertex = 0; vertex < step.dist.size(); ++vertex) {
    if (settled[vertex] || step.dist[vertex] >= INF) continue;
    const int row_fill = table_row % 2 == 0
        ? COLOR(255, 251, 235) : COLOR(254, 246, 218);
    rounded_fill({table_left, y, table_right, y + 19}, row_fill, row_fill, 5);
    setcolor(COLOR(145, 105, 0));
    fitted_text(vertex_x, y + 2, dist_x - vertex_x - 8,
                graph.nodes[vertex].id + " (biên)");
    fitted_text(dist_x, y + 2, prev_x - dist_x - 8,
                short_cost(step.dist[vertex]));
    const int predecessor = step.prev[vertex];
    fitted_text(prev_x, y + 2, table_right - prev_x - 5,
                predecessor < 0
                    ? "—" : graph.nodes[static_cast<size_t>(predecessor)].id);
    y += 20;
    ++table_row;
  }
  if (!final_state) {
    setcolor(DARKGRAY);
    text_at(PANEL_LEFT + 12, 696, "Space/Enter: tiếp   Esc: bỏ qua");
  }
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
  clearmouseclick(WM_LBUTTONDOWN);
  draw_graph_layers(graph, {}, LegendMode::none);
  for (const int vertex : via) {
    setcolor(REQUIRED_AMBER);
    setlinestyle(SOLID_LINE, 0, 3);
    circle(map_x(graph.nodes[static_cast<size_t>(vertex)]),
           map_y(graph.nodes[static_cast<size_t>(vertex)]), NODE_RADIUS + 5);
  }
  if (source >= 0)
    draw_tag(graph, source,
             source == target ? "BẮT ĐẦU / ĐÍCH" : "BẮT ĐẦU",
             source == target ? RED : GREEN);
  if (target >= 0 && target != source)
    draw_tag(graph, target, "ĐÍCH", RED);
  draw_panel_frame("Chọn lộ trình");
  setcolor(COLOR(55, 65, 80));
  int panel_y = draw_line(PANEL_LEFT + 18, 62,
                          WINDOW_WIDTH - PANEL_LEFT - 50,
                          "Nhấp trái vào một đỉnh:", 7);
  panel_y = draw_line(PANEL_LEFT + 28, panel_y,
                      WINDOW_WIDTH - PANEL_LEFT - 60,
                      "1) Chọn điểm bắt đầu", 4);
  panel_y = draw_line(PANEL_LEFT + 28, panel_y,
                      WINDOW_WIDTH - PANEL_LEFT - 60,
                      "2) Chọn điểm đích", 4);
  panel_y = draw_line(PANEL_LEFT + 28, panel_y,
                      WINDOW_WIDTH - PANEL_LEFT - 60,
                      "3) Bật/tắt tối đa 5 điểm ghé", 15);
  panel_y = draw_line(PANEL_LEFT + 18, panel_y,
                      WINDOW_WIDTH - PANEL_LEFT - 50,
                      "Enter: tính và minh họa", 4);
  panel_y = draw_line(PANEL_LEFT + 18, panel_y,
                      WINDOW_WIDTH - PANEL_LEFT - 50,
                      "R: đặt lại     Esc: đóng", 20);
  setcolor(COLOR(25, 55, 95));
  panel_y = draw_line(PANEL_LEFT + 18, panel_y,
                      WINDOW_WIDTH - PANEL_LEFT - 50, "Bắt đầu: " +
      (source < 0 ? string("—") : graph.nodes[static_cast<size_t>(source)].id), 6);
  panel_y = draw_line(PANEL_LEFT + 18, panel_y,
                      WINDOW_WIDTH - PANEL_LEFT - 50, "Đích: " +
      (target < 0 ? string("—") : graph.nodes[static_cast<size_t>(target)].id), 6);
  string via_text = "Điểm ghé: ";
  if (via.empty()) via_text += "—";
  for (size_t i = 0; i < via.size(); ++i) {
    if (i != 0) via_text += ", ";
    via_text += graph.nodes[static_cast<size_t>(via[i])].id;
  }
  panel_y = draw_line(PANEL_LEFT + 18, panel_y,
                      WINDOW_WIDTH - PANEL_LEFT - 50, via_text, 15);
  if (!message.empty()) {
    setcolor(COLOR(180, 35, 35));
    fitted_text(PANEL_LEFT + 18, panel_y, WINDOW_WIDTH - PANEL_LEFT - 50,
                message);
  }
  present_graphics();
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

void present_graphics() {
  swapbuffers();
}

void draw_graph(const Graph& graph, const GraphHighlight& highlight) {
  open_graphics();
  const LegendMode legend = highlight.dist.empty()
                                ? LegendMode::none : LegendMode::dijkstra;
  draw_graph_layers(graph, highlight, legend);
  draw_panel_frame("Thông tin");
  setcolor(COLOR(65, 70, 80));
  fitted_text(PANEL_LEFT + 18, 58, WINDOW_WIDTH - PANEL_LEFT - 50,
              "Đơn vị trên cạnh: " + edge_unit());
  present_graphics();
}

void draw_gui_route_map(const Graph& graph, const Itinerary* itinerary) {
  open_graphics();
  if (itinerary == nullptr) {
    draw_graph_layers(graph, {}, LegendMode::none);
    return;
  }
  const size_t edges = itinerary->path.empty() ? 0 : itinerary->path.size() - 1;
  draw_graph_layers(graph, {}, LegendMode::route, itinerary->path, edges,
                    itinerary);
}

bool animate_dijkstra(const Graph& graph, const DijkstraResult& run,
                      int source) {
  configure_graph_view(graph);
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
    draw_dijkstra_panel(graph, run, step_index, previous, false);
    present_graphics();
    previous = step.dist;
    if (gfx_consume_resized()) {
      draw_graph_layers(graph, {settled, step.dist, step.prev},
                        LegendMode::dijkstra);
      draw_dijkstra_panel(graph, run, step_index, previous, false);
      present_graphics();
    }
    if (!wait_step([&] {
          draw_graph_layers(graph, {settled, step.dist, step.prev},
                            LegendMode::dijkstra);
          draw_dijkstra_panel(graph, run, step_index, previous, false);
          present_graphics();
        })) {
      clearmouseclick(WM_LBUTTONDOWN);
      return false;
    }
  }
  clearmouseclick(WM_LBUTTONDOWN);
  return true;
}

bool show_distance_matrix(const Graph& graph, const PlanTrace& trace) {
  open_graphics();
  configure_graph_view(graph);
  if (gfx_window_closed()) return false;
  cleardevice();
  shadow_card({24, 20, WINDOW_WIDTH - 24, WINDOW_HEIGHT - 16});
  const vector<int> vertices = matrix_vertices(trace);
  const size_t count = vertices.size();
  setcolor(TEXT);
  settextstyle(SEMIBOLD_FONT, 0, 2);
  text_at(42, 28, "Bảng 2 - Ma trận khoảng cách");
  reset_text();
  setcolor(COLOR(70, 75, 85));
  text_at(44, 59, "Đơn vị: " + edge_unit());
  const int left = 80;
  const int top = 105;
  const int cell_width = min(120, 900 / static_cast<int>(max<size_t>(1, count + 1)));
  const int cell_height = min(58, 500 / static_cast<int>(max<size_t>(1, count + 1)));
  const PermutationEval* winner = best_permutation(trace);
  for (size_t row = 0; row <= count; ++row) {
    for (size_t column = 0; column <= count; ++column) {
      const int x1 = left + static_cast<int>(column) * cell_width;
      const int y1 = top + static_cast<int>(row) * cell_height;
      const bool header = row == 0 || column == 0;
      bool used = false;
      if (!header && winner != nullptr) {
        const int from = vertices[row - 1];
        const int to = vertices[column - 1];
        for (size_t leg = 1; leg < winner->order.size(); ++leg)
          if (winner->order[leg - 1] == from && winner->order[leg] == to)
            used = true;
      }
      setfillstyle(SOLID_FILL, header ? PRIMARY_TINT
                                     : used ? COLOR(254, 226, 226) : WHITE);
      setcolor(COLOR(203, 213, 225));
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
  if (winner != nullptr) {
    string caption = "Thứ tự tốt nhất: ";
    for (size_t i = 0; i < winner->order.size(); ++i) {
      if (i != 0) caption += " → ";
      caption += graph.nodes[static_cast<size_t>(winner->order[i])].id;
    }
    caption += winner->cost >= INF
        ? " = không có đường" : " = " + format_vnd(winner->cost) + " đồng";
    setcolor(COLOR(145, 35, 35));
    text_at(42, top + static_cast<int>(count + 1) * cell_height + 20,
            caption);
  }
  setcolor(DARKGRAY);
  text_at(42, 680, "Space/Enter: tiếp   Esc: bỏ qua");
  present_graphics();
  const bool result = hidden_mode() ? !gfx_window_closed() : wait_step();
  clearmouseclick(WM_LBUTTONDOWN);
  return result;
}

bool show_permutations(const Graph& graph, const PlanTrace& trace,
                       const vector<int>& best) {
  constexpr size_t items_per_page = 12;
  const size_t pages = max<size_t>(1, (trace.permutations.size() +
                                       items_per_page - 1) / items_per_page);
  for (size_t page = 0; page < pages; ++page) {
    if (gfx_window_closed()) {
      clearmouseclick(WM_LBUTTONDOWN);
      return false;
    }
    draw_permutation_page(graph, trace, best, page);
    present_graphics();
    if (gfx_consume_resized()) {
      draw_permutation_page(graph, trace, best, page);
      present_graphics();
    }
    if (!wait_step([&] {
          draw_permutation_page(graph, trace, best, page);
          present_graphics();
        })) {
      clearmouseclick(WM_LBUTTONDOWN);
      return false;
    }
  }
  clearmouseclick(WM_LBUTTONDOWN);
  return true;
}

bool animate_route(const Graph& graph, const Itinerary& itinerary) {
  const size_t edges = itinerary.path.empty() ? 0 : itinerary.path.size() - 1;
  vector<size_t> leg_ends;
  const vector<long long> leg_costs = route_leg_costs(graph, itinerary, &leg_ends);
  if (leg_ends.empty()) leg_ends.push_back(edges);
  const size_t first = hidden_mode() ? leg_ends.size() - 1 : 0;
  for (size_t shown = first; shown < leg_ends.size(); ++shown) {
    if (gfx_window_closed()) {
      clearmouseclick(WM_LBUTTONDOWN);
      return false;
    }
    draw_graph_layers(graph, {}, LegendMode::route, itinerary.path,
                      leg_ends[shown], &itinerary);
    draw_route_panel(graph, itinerary, leg_costs);
    present_graphics();
    if (hidden_mode()) break;
    if (shown + 1 < leg_ends.size()) {
      for (int elapsed = 0; elapsed < 450; elapsed += 15) {
        if (gfx_window_closed()) {
          clearmouseclick(WM_LBUTTONDOWN);
          return false;
        }
        if (gfx_consume_resized()) {
          draw_graph_layers(graph, {}, LegendMode::route, itinerary.path,
                            leg_ends[shown], &itinerary);
          draw_route_panel(graph, itinerary, leg_costs);
          present_graphics();
        }
        delay(15);
      }
    }
  }
  const bool result = hidden_mode() ? !gfx_window_closed() : wait_step([&] {
    draw_graph_layers(graph, {}, LegendMode::route, itinerary.path,
                      leg_ends.back(), &itinerary);
    draw_route_panel(graph, itinerary, leg_costs);
    present_graphics();
  });
  clearmouseclick(WM_LBUTTONDOWN);
  return result;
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
    if (!trace.runs.empty() && !trace.runs.front().steps.empty()) {
      const DijkstraResult& run = trace.runs.front();
      vector<long long> previous(graph.nodes.size(), INF);
      if (!trace.sources.empty())
        previous[static_cast<size_t>(trace.sources.front())] = 0;
      if (run.steps.size() > 1)
        previous = run.steps[run.steps.size() - 2].dist;
      draw_dijkstra_panel(graph, run, run.steps.size() - 1, previous, true);
    }
    present_graphics();
  } else if (view == SnapshotView::perm) {
    constexpr size_t items_per_page = 12;
    size_t winner_index = 0;
    for (size_t i = 0; i < trace.permutations.size(); ++i)
      if (trace.permutations[i].order == itinerary.order) {
        winner_index = i;
        break;
      }
    draw_permutation_page(graph, trace, itinerary.order,
                          winner_index / items_per_page);
    present_graphics();
  } else {
    (void)show_distance_matrix(graph, trace);
  }
}

size_t demo_frame_count(const Itinerary& itinerary, const PlanTrace& trace) {
  size_t count = 1;  // distance matrix
  for (const DijkstraResult& run : trace.runs) count += run.steps.size();
  count += max<size_t>(1, (trace.permutations.size() + 11) / 12);
  count += max<size_t>(1, itinerary.order.size() > 1
                              ? itinerary.order.size() - 1 : 1);
  return count;
}

void draw_demo_header(size_t frame, size_t count, const string& phase) {
  // This overlay turns the legacy algorithm panel into the same padded card
  // used by the main GUI without disturbing the table drawn below it.
  rounded_fill({PANEL_LEFT, 64, WINDOW_WIDTH - 16, 140}, CARD, CARD, 12);
  setcolor(TEXT);
  settextstyle(SEMIBOLD_FONT, 0, 2);
  fitted_text(PANEL_LEFT + 16, 76, WINDOW_WIDTH - PANEL_LEFT - 48, phase);
  reset_text();
  setcolor(SECONDARY);
  text_at(PANEL_LEFT + 16, 108,
          "Khung " + to_string(frame + 1) + "/" + to_string(count));
  const int progress_left = PANEL_LEFT + 16;
  const int progress_right = WINDOW_WIDTH - 32;
  rounded_fill({progress_left, 130, progress_right, 136}, DIVIDER, DIVIDER, 3);
  const int progress = progress_left + static_cast<int>(
      (progress_right - progress_left) * (frame + 1) / max<size_t>(1, count));
  rounded_fill({progress_left, 130, progress, 136}, PRIMARY, PRIMARY, 3);
}

void draw_demo_frame(const Graph& graph, const Itinerary& itinerary,
                     const PlanTrace& trace, size_t frame) {
  open_graphics();
  const size_t frame_count = demo_frame_count(itinerary, trace);
  size_t cursor = 0;
  for (size_t run_index = 0; run_index < trace.runs.size(); ++run_index) {
    const DijkstraResult& run = trace.runs[run_index];
    if (frame < cursor + run.steps.size()) {
      const size_t step_index = frame - cursor;
      vector<bool> settled(graph.nodes.size(), false);
      for (size_t i = 0; i <= step_index; ++i) {
        const int vertex = run.steps[i].settled;
        if (vertex >= 0) settled[static_cast<size_t>(vertex)] = true;
      }
      vector<long long> previous(graph.nodes.size(), INF);
      if (run_index < trace.sources.size())
        previous[static_cast<size_t>(trace.sources[run_index])] = 0;
      if (step_index > 0) previous = run.steps[step_index - 1].dist;
      const DijkstraStep& step = run.steps[step_index];
      draw_graph_layers(graph, {settled, step.dist, step.prev},
                        LegendMode::dijkstra);
      draw_dijkstra_panel(graph, run, step_index, previous, true, 90);
      const string source = run_index < trace.sources.size()
          ? graph.nodes[static_cast<size_t>(trace.sources[run_index])].id : "?";
      draw_demo_header(frame, frame_count,
                       "Dijkstra từ " + source + " (" +
                           to_string(run_index + 1) + "/" +
                           to_string(trace.runs.size()) + ")");
      return;
    }
    cursor += run.steps.size();
  }

  if (frame == cursor) {
    draw_graph_layers(graph, {}, LegendMode::none);
    draw_panel_frame("Ma trận khoảng cách");
    const vector<int> vertices = matrix_vertices(trace);
    const int count = static_cast<int>(vertices.size());
    const int cell = count == 0 ? 34 : min(38, 268 / (count + 1));
    const int left = PANEL_LEFT + 10;
    const int top = 150;
    for (int row = 0; row <= count; ++row) {
      for (int column = 0; column <= count; ++column) {
        const int x = left + column * cell;
        const int y = top + row * 30;
        const bool header = row == 0 || column == 0;
        setfillstyle(SOLID_FILL, header ? COLOR(224, 234, 247) : WHITE);
        setcolor(COLOR(160, 170, 185));
        bar(x, y, x + cell, y + 30);
        rectangle(x, y, x + cell, y + 30);
        string value;
        if (row == 0 && column == 0) value = "-";
        else if (row == 0)
          value = graph.nodes[static_cast<size_t>(vertices[column - 1])].id;
        else if (column == 0)
          value = graph.nodes[static_cast<size_t>(vertices[row - 1])].id;
        else
          value = short_cost(matrix_distance(trace, vertices[row - 1],
                                              vertices[column - 1]));
        setcolor(header ? COLOR(25, 55, 95) : COLOR(55, 65, 80));
        settextjustify(CENTER_TEXT, CENTER_TEXT);
        text_at(x + cell / 2, y + 15, value);
        reset_text();
      }
    }
    draw_demo_header(frame, frame_count, "Ma trận khoảng cách");
    return;
  }
  ++cursor;

  const size_t permutation_pages =
      max<size_t>(1, (trace.permutations.size() + 11) / 12);
  if (frame < cursor + permutation_pages) {
    draw_permutation_page(graph, trace, itinerary.order, frame - cursor,
                          true);
    draw_demo_header(frame, frame_count, "Hoán vị");
    return;
  }
  cursor += permutation_pages;

  vector<size_t> leg_ends;
  const vector<long long> leg_costs = route_leg_costs(graph, itinerary, &leg_ends);
  if (leg_ends.empty())
    leg_ends.push_back(itinerary.path.empty() ? 0 : itinerary.path.size() - 1);
  const size_t shown = min(frame - cursor, leg_ends.size() - 1);
  draw_graph_layers(graph, {}, LegendMode::route, itinerary.path,
                    leg_ends[shown], &itinerary);
  draw_route_panel(graph, itinerary, leg_costs, 90);
  draw_demo_header(frame, frame_count, "Lộ trình");
}

void select_route_in_window(const Graph& graph) {
  open_graphics();
  int source = -1;
  int target = -1;
  vector<int> via;
  string message;
  draw_selection(graph, source, target, via, message);
  while (true) {
    if (gfx_consume_resized())
      draw_selection(graph, source, target, via, message);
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
  if (!gfx_last_write_ok())
    throw runtime_error("không ghi được tệp ảnh " + filename);
}

}  // namespace route

#endif
