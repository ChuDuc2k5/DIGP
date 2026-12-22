#if defined(_WIN32) && defined(DIGP_GRAPHICS)

#include "gui_app.hpp"

#include "datasets.hpp"
#include "format.hpp"
#include "graphics.h"
#include "planner.hpp"
#include "report.hpp"
#include "visual.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace std;

namespace route {
namespace {

constexpr int WINDOW_WIDTH = 1100;
constexpr int WINDOW_HEIGHT = 720;
constexpr int TOOLBAR_BOTTOM = 55;
constexpr int GRAPH_LEFT = 32;
constexpr int GRAPH_TOP = 82;
constexpr int GRAPH_RIGHT = 748;
constexpr int GRAPH_BOTTOM = 638;
constexpr int PANEL_LEFT = 780;
constexpr int NODE_RADIUS = 18;
constexpr int BACKGROUND = COLOR(244, 246, 251);
constexpr int CARD = COLOR(255, 255, 255);
constexpr int SHADOW = COLOR(227, 232, 240);
constexpr int DIVIDER = COLOR(229, 233, 240);
constexpr int PRIMARY = COLOR(37, 99, 235);
constexpr int PRIMARY_HOVER = COLOR(29, 78, 216);
constexpr int PRIMARY_TINT = COLOR(219, 234, 254);
constexpr int TEXT = COLOR(31, 41, 55);
constexpr int SECONDARY = COLOR(107, 114, 128);
constexpr int ROUTE_RED = COLOR(220, 38, 38);
constexpr int START_GREEN = COLOR(22, 163, 74);
constexpr int AMBER = COLOR(245, 158, 11);

struct Rect {
  int left;
  int top;
  int right;
  int bottom;

  bool contains(int x, int y) const {
    return x >= left && x <= right && y >= top && y <= bottom;
  }
};

struct ToolbarItem {
  GuiMode mode;
  string label;
  Rect bounds;
};

const vector<ToolbarItem>& toolbar_items() {
  static const vector<ToolbarItem> items = {
      {GuiMode::data, "Dữ liệu", {385, 10, 475, 45}},
      {GuiMode::places, "Địa điểm", {483, 10, 585, 45}},
      {GuiMode::route, "Tìm lộ trình", {593, 10, 725, 45}},
      {GuiMode::demo, "Minh họa", {733, 10, 831, 45}}};
  return items;
}

const Rect RESET_BUTTON{839, 10, 932, 45};
const Rect EXIT_BUTTON{1002, 10, 1084, 45};
const Rect COMPUTE_BUTTON{796, 573, 938, 610};
const Rect CLEAR_BUTTON{946, 573, 1074, 610};
const Rect PREVIOUS_BUTTON{800, 662, 878, 696};
const Rect NEXT_BUTTON{884, 662, 972, 696};
const Rect SKIP_BUTTON{978, 662, 1064, 696};
const Rect PAGE_PREVIOUS{822, 665, 902, 700};
const Rect PAGE_NEXT{968, 665, 1048, 700};

void text_at(int x, int y, const string& text) {
  outtextxy(x, y, const_cast<char*>(text.c_str()));
}

int measured_width(const string& text) {
  return textwidth(const_cast<char*>(text.c_str()));
}

int measured_height(const string& text = "Ag") {
  return textheight(const_cast<char*>(text.c_str()));
}

void erase_last_utf8(string& text) {
  if (text.empty()) return;
  size_t position = text.size() - 1;
  while (position > 0 &&
         (static_cast<unsigned char>(text[position]) & 0xc0) == 0x80)
    --position;
  text.erase(position);
}

string ellipsized(string text, int available) {
  if (measured_width(text) <= available) return text;
  const string suffix = "…";
  while (!text.empty() && measured_width(text + suffix) > available)
    erase_last_utf8(text);
  return text.empty() && measured_width(suffix) > available ? "" : text + suffix;
}

void fitted_text(int x, int y, int available, const string& text) {
  text_at(x, y, ellipsized(text, max(0, available)));
}

int draw_line(int x, int y, int available, const string& text, int gap = 3) {
  fitted_text(x, y, available, text);
  return y + measured_height(text) + gap;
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

void centered_text(int x, int y, const string& text) {
  const int width = textwidth(const_cast<char*>(text.c_str()));
  const int height = textheight(const_cast<char*>(text.c_str()));
  settextjustify(LEFT_TEXT, TOP_TEXT);
  text_at(x - width / 2, y - height / 2, text);
}

void fitted_centered_text(const Rect& bounds, const string& text,
                          int font = SEMIBOLD_FONT, int max_size = 2) {
  const int available = bounds.right - bounds.left - 20;
  int size = max_size;
  settextstyle(font, 0, size);
  while (size > 1 && textwidth(const_cast<char*>(text.c_str())) > available) {
    --size;
    settextstyle(font, 0, size);
  }
  centered_text((bounds.left + bounds.right) / 2,
                (bounds.top + bounds.bottom) / 2, text);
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

int draw_chip(int x, int y, const string& label, int fill, int color,
              int outline) {
  reset_text();
  const int width = min(measured_width(label) + 18, WINDOW_WIDTH - 24 - x);
  rounded_fill({x, y, x + width, y + 24}, fill, outline, 12);
  setcolor(color);
  settextjustify(CENTER_TEXT, CENTER_TEXT);
  text_at(x + width / 2, y + 12, ellipsized(label, width - 14));
  reset_text();
  return width;
}

void draw_button(const Rect& bounds, const string& label, bool active,
                 bool hovered = false, bool primary = false) {
  const bool exit = bounds.left == EXIT_BUTTON.left;
  const bool primary_action = bounds.left == COMPUTE_BUTTON.left;
  const bool filled = active || primary_action || primary;
  const int fill = filled ? (hovered ? PRIMARY_HOVER : PRIMARY)
                          : hovered ? PRIMARY_TINT : CARD;
  const int outline = filled ? fill : exit ? ROUTE_RED
                                      : COLOR(148, 163, 184);
  rounded_fill(bounds, fill, outline,
               (bounds.bottom - bounds.top) / 2);
  setcolor(filled ? WHITE : exit ? ROUTE_RED : hovered ? PRIMARY_HOVER : TEXT);
  settextjustify(CENTER_TEXT, CENTER_TEXT);
  text_at((bounds.left + bounds.right) / 2,
          (bounds.top + bounds.bottom) / 2, label);
  reset_text();
}

void draw_toolbar(GuiMode mode, int hover_x, int hover_y) {
  clearcliprect();
  setfillstyle(SOLID_FILL, CARD);
  bar(0, 0, WINDOW_WIDTH, TOOLBAR_BOTTOM);
  setfillstyle(SOLID_FILL, SHADOW);
  bar(0, TOOLBAR_BOTTOM, WINDOW_WIDTH, TOOLBAR_BOTTOM + 3);
  setcolor(TEXT);
  settextstyle(SEMIBOLD_FONT, 0, 1);
  text_at(16, 18, "DIGP · Lộ trình chi phí thấp nhất");
  reset_text();
  for (const ToolbarItem& item : toolbar_items())
    draw_button(item.bounds, item.label, item.mode == mode,
                item.bounds.contains(hover_x, hover_y));
  draw_button(RESET_BUTTON, "Đặt lại", false,
              RESET_BUTTON.contains(hover_x, hover_y));
  draw_button(EXIT_BUTTON, "Thoát", false,
              EXIT_BUTTON.contains(hover_x, hover_y));
}

void draw_panel(const string& title) {
  shadow_card({PANEL_LEFT, 64, WINDOW_WIDTH - 16, WINDOW_HEIGHT - 16});
  setcliprect(PANEL_LEFT, 64, WINDOW_WIDTH - 16, WINDOW_HEIGHT - 16);
  setcolor(TEXT);
  settextstyle(SEMIBOLD_FONT, 0, 2);
  fitted_text(PANEL_LEFT + 16, 76, WINDOW_WIDTH - PANEL_LEFT - 48, title);
  reset_text();
}

struct Mapping {
  double min_x = 0;
  double max_x = 0;
  double min_y = 0;
  double max_y = 0;
};

Mapping mapping_for(const Graph& graph) {
  Mapping result;
  if (graph.nodes.empty()) return result;
  result.min_x = result.max_x = graph.nodes.front().x;
  result.min_y = result.max_y = graph.nodes.front().y;
  for (const Node& node : graph.nodes) {
    result.min_x = min(result.min_x, node.x);
    result.max_x = max(result.max_x, node.x);
    result.min_y = min(result.min_y, node.y);
    result.max_y = max(result.max_y, node.y);
  }
  return result;
}

int map_value(double value, double low_value, double high_value,
              int low, int high) {
  if (low_value == high_value) return (low + high) / 2;
  return low + static_cast<int>(lround(
      (value - low_value) * (high - low) / (high_value - low_value)));
}

pair<int, int> node_point(const Graph& graph, const Mapping& mapping,
                          int vertex) {
  const Node& node = graph.nodes[static_cast<size_t>(vertex)];
  return {map_value(node.x, mapping.min_x, mapping.max_x,
                    GRAPH_LEFT + NODE_RADIUS + 12,
                    GRAPH_RIGHT - NODE_RADIUS - 12),
          map_value(node.y, mapping.min_y, mapping.max_y,
                    GRAPH_TOP + NODE_RADIUS + 12,
                    GRAPH_BOTTOM - NODE_RADIUS - 12)};
}

bool path_edge(const vector<int>& path, int u, int v) {
  for (size_t i = 1; i < path.size(); ++i)
    if ((path[i - 1] == u && path[i] == v) ||
        (path[i - 1] == v && path[i] == u))
      return true;
  return false;
}

string short_cost(long long cost) {
  return cost % 1000 == 0 ? to_string(cost / 1000) : format_vnd(cost);
}

void draw_selection_nodes(const Graph& graph, int selected, int source,
                          int target, const vector<int>& via) {
  const Mapping mapping = mapping_for(graph);
  for (size_t i = 0; i < graph.nodes.size(); ++i) {
    const bool is_via = find(via.begin(), via.end(), static_cast<int>(i)) !=
                        via.end();
    if (static_cast<int>(i) != source && static_cast<int>(i) != target &&
        !is_via && static_cast<int>(i) != selected)
      continue;
    const auto point = node_point(graph, mapping, static_cast<int>(i));
    int fill = COLOR(255, 238, 185);
    int outline = COLOR(235, 135, 20);
    if (static_cast<int>(i) == source) {
      fill = COLOR(220, 252, 231);
      outline = START_GREEN;
    } else if (static_cast<int>(i) == target) {
      fill = COLOR(254, 226, 226);
      outline = ROUTE_RED;
    }
    setfillstyle(SOLID_FILL, fill);
    setcolor(outline);
    setlinestyle(SOLID_LINE, 0, static_cast<int>(i) == selected ? 4 : 2);
    fillellipse(point.first, point.second, NODE_RADIUS, NODE_RADIUS);
    if (is_via) {
      setcolor(AMBER);
      setlinestyle(SOLID_LINE, 0, 3);
      circle(point.first, point.second, NODE_RADIUS + 5);
    }
    setcolor(BLACK);
    centered_text(point.first, point.second, graph.nodes[i].id);
    reset_text();
  }
  setlinestyle(SOLID_LINE, 0, 1);
}

void draw_graph_area(const Graph& graph, int selected, int source, int target,
                     const vector<int>& via,
                     const optional<Itinerary>& itinerary) {
  shadow_card({16, 64, PANEL_LEFT - 16, WINDOW_HEIGHT - 16});
  const Mapping mapping = mapping_for(graph);
  const vector<int> empty_path;
  const vector<int>& path = itinerary ? itinerary->path : empty_path;
  for (size_t u = 0; u < graph.adj.size(); ++u) {
    for (const auto& edge : graph.adj[u]) {
      const int v = edge.first;
      if (v < 0 || static_cast<size_t>(v) <= u) continue;
      const bool incident = selected >= 0 &&
                            (static_cast<int>(u) == selected || v == selected);
      const bool route_edge = path_edge(path, static_cast<int>(u), v);
      setcolor(route_edge ? ROUTE_RED : incident ? AMBER
                                                : COLOR(203, 213, 225));
      setlinestyle(SOLID_LINE, 0, route_edge ? 4 : incident ? 3 : 1);
      const auto from = node_point(graph, mapping, static_cast<int>(u));
      const auto to = node_point(graph, mapping, v);
      line(from.first, from.second, to.first, to.second);
      const string weight = short_cost(edge.second);
      const int x = (from.first + to.first) / 2;
      const int y = (from.second + to.second) / 2;
      rounded_fill({x - 16, y - 9, x + 16, y + 9}, CARD,
                   COLOR(203, 213, 225), 8);
      setcolor(route_edge ? ROUTE_RED : SECONDARY);
      settextjustify(CENTER_TEXT, CENTER_TEXT);
      text_at(x, y, weight);
      reset_text();
    }
  }
  setlinestyle(SOLID_LINE, 0, 1);

  for (size_t i = 0; i < graph.nodes.size(); ++i) {
    const auto point = node_point(graph, mapping, static_cast<int>(i));
    int fill = WHITE;
    int outline = COLOR(51, 65, 85);
    if (static_cast<int>(i) == source) {
      fill = COLOR(220, 252, 231);
      outline = START_GREEN;
    } else if (static_cast<int>(i) == target) {
      fill = COLOR(254, 226, 226);
      outline = ROUTE_RED;
    } else if (find(via.begin(), via.end(), static_cast<int>(i)) != via.end()) {
      fill = COLOR(255, 251, 235);
      outline = AMBER;
    } else if (static_cast<int>(i) == selected) {
      fill = PRIMARY_TINT;
      outline = PRIMARY;
    }
    setfillstyle(SOLID_FILL, fill);
    setcolor(outline);
    setlinestyle(SOLID_LINE, 0, static_cast<int>(i) == selected ? 4 : 2);
    fillellipse(point.first, point.second, NODE_RADIUS, NODE_RADIUS);
    setcolor(TEXT);
    settextstyle(SEMIBOLD_FONT, 0, 1);
    centered_text(point.first, point.second, graph.nodes[i].id);
    reset_text();
  }
  setlinestyle(SOLID_LINE, 0, 1);
}

int pick_node(const Graph& graph, int x, int y) {
  const Mapping mapping = mapping_for(graph);
  int best = -1;
  double distance_best = NODE_RADIUS + 10.0;
  for (size_t i = 0; i < graph.nodes.size(); ++i) {
    const auto point = node_point(graph, mapping, static_cast<int>(i));
    const double distance = hypot(static_cast<double>(x - point.first),
                                  static_cast<double>(y - point.second));
    if (distance <= distance_best) {
      distance_best = distance;
      best = static_cast<int>(i);
    }
  }
  return best;
}

size_t edge_count(const Graph& graph) {
  size_t count = 0;
  for (const auto& edges : graph.adj) count += edges.size();
  return count / 2;
}

struct AppState {
  Graph graph;
  string edges_file;
  string nodes_file;
  vector<DataSource> data_sources;
  GuiMode mode = GuiMode::route;
  int source = -1;
  int target = -1;
  vector<int> via;
  optional<Itinerary> itinerary;
  PlanTrace trace;
  int selected_place = -1;
  size_t place_page = 0;
  size_t demo_frame = 0;
  string message;
};

void clear_route(AppState& state) {
  state.source = -1;
  state.target = -1;
  state.via.clear();
  state.itinerary.reset();
  state.trace = {};
  state.demo_frame = 0;
  state.message.clear();
}

void draw_data_panel(const AppState& state) {
  draw_panel("Dữ liệu");
  setcolor(COLOR(70, 75, 85));
  int y = draw_line(PANEL_LEFT + 16, 108, WINDOW_WIDTH - PANEL_LEFT - 48,
                    "Chọn bộ dữ liệu trong data/:", 10);
  for (const DataSource& source : state.data_sources) {
    const bool active = filesystem::path(source.edges_file).filename() ==
                        filesystem::path(state.edges_file).filename();
    if (active) {
      rounded_fill({PANEL_LEFT + 8, y - 4, WINDOW_WIDTH - 24, y + 22},
                   PRIMARY_TINT, PRIMARY_TINT, 9);
    }
    setcolor(active ? COLOR(25, 85, 155) : COLOR(55, 65, 80));
    fitted_text(PANEL_LEFT + 18, y, WINDOW_WIDTH - PANEL_LEFT - 58,
                (active ? "● " : "  ") + source.name);
    y += max(30, measured_height(source.name) + 8);
  }
  setcolor(COLOR(25, 55, 95));
  y = 570;
  y = draw_line(PANEL_LEFT + 16, y, WINDOW_WIDTH - PANEL_LEFT - 48,
                "Đang dùng: " + state.edges_file, 7);
  y = draw_line(PANEL_LEFT + 16, y, WINDOW_WIDTH - PANEL_LEFT - 48,
                "Số đỉnh: " + to_string(state.graph.nodes.size()), 7);
  y = draw_line(PANEL_LEFT + 16, y, WINDOW_WIDTH - PANEL_LEFT - 48,
                "Số cạnh: " + to_string(edge_count(state.graph)), 7);
  if (!state.message.empty()) {
    setcolor(COLOR(180, 35, 35));
    fitted_text(PANEL_LEFT + 16, y, WINDOW_WIDTH - PANEL_LEFT - 48,
                state.message);
  }
}

constexpr size_t PLACE_ROWS = 20;

void draw_places_panel(const AppState& state, int hover_x, int hover_y) {
  draw_panel("Địa điểm");
  setcolor(COLOR(70, 75, 85));
  int y = draw_line(PANEL_LEFT + 16, 108, WINDOW_WIDTH - PANEL_LEFT - 48,
                    "Mã / tên", 5);
  const size_t begin = state.place_page * PLACE_ROWS;
  const size_t end = min(state.graph.nodes.size(), begin + PLACE_ROWS);
  for (size_t i = begin; i < end; ++i) {
    const Rect row{PANEL_LEFT + 12, y - 3, WINDOW_WIDTH - 28, y + 22};
    const bool active = static_cast<int>(i) == state.selected_place;
    if (active || row.contains(hover_x, hover_y)) {
      rounded_fill(row, active ? PRIMARY_TINT : COLOR(248, 250, 252),
                   active ? PRIMARY_TINT : COLOR(248, 250, 252), 8);
    }
    const Node& node = state.graph.nodes[i];
    setcolor(active ? COLOR(165, 85, 0) : COLOR(55, 65, 80));
    settextstyle(SEMIBOLD_FONT, 0, 1);
    text_at(PANEL_LEFT + 14, y, node.id);
    const int code_width = textwidth(const_cast<char*>(node.id.c_str()));
    reset_text();
    setcolor(active ? COLOR(165, 85, 0) : SECONDARY);
    const string degree = "bậc " + to_string(state.graph.adj[i].size());
    const int chip_width = textwidth(const_cast<char*>(degree.c_str())) + 16;
    if (!node.name.empty() && node.name != node.id) {
      const int name_x = PANEL_LEFT + 20 + code_width;
      fitted_text(name_x, y,
                  WINDOW_WIDTH - 42 - chip_width - name_x, node.name);
    }
    rounded_fill({WINDOW_WIDTH - 34 - chip_width, y - 3,
                  WINDOW_WIDTH - 34, y + 20}, COLOR(241, 245, 249),
                 COLOR(226, 232, 240), 11);
    setcolor(SECONDARY);
    fitted_centered_text({WINDOW_WIDTH - 34 - chip_width, y - 3,
                          WINDOW_WIDTH - 34, y + 20}, degree,
                         DEFAULT_FONT, 1);
    y += max(26, measured_height(node.name) + 7);
  }
  const size_t pages = max<size_t>(1, (state.graph.nodes.size() + PLACE_ROWS - 1) /
                                        PLACE_ROWS);
  draw_button(PAGE_PREVIOUS, "◀ Trước", false,
              PAGE_PREVIOUS.contains(hover_x, hover_y));
  draw_button(PAGE_NEXT, "Sau ▶", false, PAGE_NEXT.contains(hover_x, hover_y));
  setcolor(COLOR(70, 75, 85));
  settextjustify(CENTER_TEXT, CENTER_TEXT);
  text_at(935, 682, to_string(state.place_page + 1) + "/" + to_string(pages));
  reset_text();
}

string node_name(const AppState& state, int vertex) {
  return vertex < 0 ? "—" : state.graph.nodes[static_cast<size_t>(vertex)].id;
}

vector<long long> gui_leg_costs(const AppState& state) {
  vector<long long> costs;
  if (!state.itinerary) return costs;
  size_t cursor = 0;
  const size_t edge_count = state.itinerary->path.empty()
                                ? 0 : state.itinerary->path.size() - 1;
  for (size_t leg = 1; leg < state.itinerary->order.size(); ++leg) {
    size_t end = cursor;
    while (end < state.itinerary->path.size() &&
           state.itinerary->path[end] != state.itinerary->order[leg])
      ++end;
    end = min(end, edge_count);
    vector<int> leg_path(
        state.itinerary->path.begin() + static_cast<ptrdiff_t>(cursor),
        state.itinerary->path.begin() + static_cast<ptrdiff_t>(end + 1));
    costs.push_back(path_cost(state.graph, leg_path));
    cursor = end;
  }
  return costs;
}

string gui_edge_unit(const Graph& graph) {
  for (const auto& neighbors : graph.adj)
    for (const auto& edge : neighbors)
      if (edge.second % 1000 != 0) return "đồng";
  return "nghìn đồng";
}

void draw_route_panel(const AppState& state, int hover_x, int hover_y) {
  draw_panel("Tìm lộ trình");
  setcolor(SECONDARY);
  int y = draw_line(PANEL_LEFT + 16, 108, WINDOW_WIDTH - PANEL_LEFT - 48,
                    "Lựa chọn:", 4);
  int chip_x = PANEL_LEFT + 16;
  chip_x += draw_chip(chip_x, y, "Bắt đầu: " + node_name(state, state.source),
                      COLOR(220, 252, 231), START_GREEN,
                      COLOR(187, 247, 208)) + 6;
  const string target_label = "Đích: " + node_name(state, state.target);
  if (chip_x + measured_width(target_label) + 18 > WINDOW_WIDTH - 24) {
    chip_x = PANEL_LEFT + 16;
    y += 29;
  }
  draw_chip(chip_x, y, target_label, COLOR(254, 226, 226), ROUTE_RED,
            COLOR(254, 202, 202));
  y += 31;
  chip_x = PANEL_LEFT + 16;
  if (state.via.empty()) {
    draw_chip(chip_x, y, "Điểm ghé: —", COLOR(255, 251, 235),
              COLOR(180, 83, 9), COLOR(253, 230, 138));
  } else {
    for (size_t i = 0; i < state.via.size(); ++i) {
      const string label = "Qua: " + node_name(state, state.via[i]);
      const int width = textwidth(const_cast<char*>(label.c_str())) + 18;
      if (chip_x + width > WINDOW_WIDTH - 24) {
        chip_x = PANEL_LEFT + 16;
        y += 29;
      }
      chip_x += draw_chip(chip_x, y, label, COLOR(255, 251, 235),
                          COLOR(180, 83, 9), COLOR(253, 230, 138)) + 5;
    }
  }
  y += 24 + 10;

  if (state.itinerary) {
    const vector<long long> costs = gui_leg_costs(state);
    setcolor(TEXT);
    settextstyle(SEMIBOLD_FONT, 0, 1);
    text_at(PANEL_LEFT + 16, y, "Các chặng:");
    y += measured_height("Các chặng:") + 5;
    reset_text();
    setcolor(COLOR(55, 65, 80));
    for (size_t i = 1; i < state.itinerary->order.size(); ++i) {
      const string leg = to_string(i) + ". " +
          node_name(state, state.itinerary->order[i - 1]) + " → " +
          node_name(state, state.itinerary->order[i]);
      const string cost = (i - 1 < costs.size() ? format_vnd(costs[i - 1]) : "?") +
          " đồng";
      draw_columns(PANEL_LEFT + 20, WINDOW_WIDTH - 32, y, leg, cost);
      y += measured_height(leg) + 3;
    }

    y += 7;
    setcolor(COLOR(25, 55, 95));
    text_at(PANEL_LEFT + 16, y, "Dãy đỉnh đầy đủ:");
    y += measured_height("Dãy đỉnh đầy đủ:") + 4;
    setcolor(COLOR(55, 65, 80));
    string line_text;
    for (const int vertex : state.itinerary->path) {
      const string token = (line_text.empty() ? "" : " → ") +
                           node_name(state, vertex);
      const string candidate = line_text + token;
      if (!line_text.empty() &&
          textwidth(const_cast<char*>(candidate.c_str())) >
              WINDOW_WIDTH - PANEL_LEFT - 52) {
        fitted_text(PANEL_LEFT + 20, y, WINDOW_WIDTH - PANEL_LEFT - 52,
                    line_text);
        y += measured_height(line_text) + 2;
        line_text = node_name(state, vertex);
      } else {
        line_text = candidate;
      }
    }
    if (!line_text.empty()) {
      fitted_text(PANEL_LEFT + 20, y, WINDOW_WIDTH - PANEL_LEFT - 52,
                  line_text);
      y += measured_height(line_text) + 5;
    }
    setcolor(SECONDARY);
    y = draw_line(PANEL_LEFT + 20, y, WINDOW_WIDTH - PANEL_LEFT - 52,
                  "Số cạnh: " + to_string(state.itinerary->path.empty()
                      ? 0 : state.itinerary->path.size() - 1) +
                  "  ·  đơn vị: " + gui_edge_unit(state.graph), 6);
    // The total sits right above the action buttons so it can never cover them.
    const int total_top = max(y, COMPUTE_BUTTON.top - 54);
    const Rect total_box{PANEL_LEFT + 14, total_top, WINDOW_WIDTH - 28,
                         min(total_top + 44, COMPUTE_BUTTON.top - 8)};
    rounded_fill(total_box,
                 PRIMARY_TINT, PRIMARY_TINT, 10);
    setcolor(PRIMARY_HOVER);
    fitted_centered_text(total_box,
                         "Tổng: " + format_vnd(state.itinerary->cost) + " đồng");
  }
  if (!state.message.empty()) {
    rounded_fill({PANEL_LEFT + 14, 505, WINDOW_WIDTH - 26, 548},
                 COLOR(255, 251, 235), COLOR(253, 230, 138), 9);
    setcolor(COLOR(180, 83, 9));
    fitted_text(PANEL_LEFT + 24, 518, WINDOW_WIDTH - PANEL_LEFT - 74,
                state.message);
  }
  draw_button(COMPUTE_BUTTON, "Tính lộ trình", false,
              COMPUTE_BUTTON.contains(hover_x, hover_y));
  draw_button(CLEAR_BUTTON, "Xóa chọn", false,
              CLEAR_BUTTON.contains(hover_x, hover_y));
  setcolor(DARKGRAY);
  fitted_text(PANEL_LEFT + 16, 630, WINDOW_WIDTH - PANEL_LEFT - 48,
              "R: đặt lại    Esc: về console");
}

void draw_demo_controls(const AppState& state, int hover_x, int hover_y) {
  if (!state.itinerary) {
    draw_panel("Minh họa");
    setcolor(COLOR(180, 35, 35));
    fitted_text(PANEL_LEFT + 18, 102, WINDOW_WIDTH - PANEL_LEFT - 50,
                "Hãy tìm lộ trình trước");
    return;
  }
  rounded_fill({PANEL_LEFT + 12, 654, WINDOW_WIDTH - 28, 702}, CARD, DIVIDER, 12);
  draw_button(PREVIOUS_BUTTON, "◀ Trước", false,
              PREVIOUS_BUTTON.contains(hover_x, hover_y));
  draw_button(NEXT_BUTTON, "Tiếp ▶", false,
              NEXT_BUTTON.contains(hover_x, hover_y), true);
  draw_button(SKIP_BUTTON, "Bỏ qua", false,
              SKIP_BUTTON.contains(hover_x, hover_y));
}

void draw_app(const AppState& state, int hover_x, int hover_y) {
  clearcliprect();
  setbkcolor(BACKGROUND);
  cleardevice();
  if (state.mode == GuiMode::demo && state.itinerary)
    draw_demo_frame(state.graph, *state.itinerary, state.trace,
                    state.demo_frame);
  else if (state.mode == GuiMode::route) {
    draw_gui_route_map(state.graph,
                       state.itinerary ? &*state.itinerary : nullptr);
    if (!state.itinerary)
      draw_selection_nodes(state.graph, -1, state.source, state.target,
                           state.via);
  }
  else
    draw_graph_area(state.graph,
                    state.mode == GuiMode::places ? state.selected_place : -1,
                    state.source, state.target, state.via,
                    optional<Itinerary>{});

  if (state.mode == GuiMode::data) draw_data_panel(state);
  else if (state.mode == GuiMode::places)
    draw_places_panel(state, hover_x, hover_y);
  else if (state.mode == GuiMode::route)
    draw_route_panel(state, hover_x, hover_y);
  else
    draw_demo_controls(state, hover_x, hover_y);
  draw_toolbar(state.mode, hover_x, hover_y);
  present_graphics();
}

int hover_id(const AppState& state, int x, int y) {
  const vector<ToolbarItem>& items = toolbar_items();
  for (size_t i = 0; i < items.size(); ++i)
    if (items[i].bounds.contains(x, y)) return 10 + static_cast<int>(i);
  if (RESET_BUTTON.contains(x, y)) return 20;
  if (EXIT_BUTTON.contains(x, y)) return 21;

  if (state.mode == GuiMode::data) {
    int row_y = 121;
    for (size_t i = 0; i < state.data_sources.size(); ++i) {
      if (Rect{PANEL_LEFT + 12, row_y - 4, WINDOW_WIDTH - 28, row_y + 22}
              .contains(x, y))
        return 1000 + static_cast<int>(i);
      row_y += 30;
    }
  } else if (state.mode == GuiMode::places) {
    if (PAGE_PREVIOUS.contains(x, y)) return 30;
    if (PAGE_NEXT.contains(x, y)) return 31;
    int row_y = 132;
    const size_t begin = state.place_page * PLACE_ROWS;
    const size_t end = min(state.graph.nodes.size(), begin + PLACE_ROWS);
    for (size_t i = begin; i < end; ++i) {
      if (Rect{PANEL_LEFT + 12, row_y - 3, WINDOW_WIDTH - 28, row_y + 22}
              .contains(x, y))
        return 2000 + static_cast<int>(i);
      row_y += 26;
    }
  } else if (state.mode == GuiMode::route) {
    if (COMPUTE_BUTTON.contains(x, y)) return 40;
    if (CLEAR_BUTTON.contains(x, y)) return 41;
  } else if (state.itinerary) {
    if (PREVIOUS_BUTTON.contains(x, y)) return 50;
    if (NEXT_BUTTON.contains(x, y)) return 51;
    if (SKIP_BUTTON.contains(x, y)) return 52;
  }

  if (state.mode == GuiMode::places || state.mode == GuiMode::route) {
    const int vertex = pick_node(state.graph, x, y);
    if (vertex >= 0) return 3000 + vertex;
  }
  return -1;
}

void compute_route(AppState& state) {
  if (state.source < 0 || state.target < 0) {
    state.message = "Hãy chọn đủ điểm bắt đầu và đích.";
    return;
  }
  state.trace = {};
  state.itinerary = plan(state.graph, state.source, state.target,
                         state.via, &state.trace);
  clearmouseclick(WM_LBUTTONDOWN);
  if (!state.itinerary) {
    state.message = "Không có lộ trình";
    return;
  }
  state.message.clear();
  state.demo_frame = 0;
  print_itinerary(cout, state.graph, *state.itinerary);
}

void select_route_node(AppState& state, int vertex) {
  state.message.clear();
  state.itinerary.reset();
  state.trace = {};
  if (state.source < 0) state.source = vertex;
  else if (state.target < 0) state.target = vertex;
  else if (vertex == state.source || vertex == state.target)
    state.message = "Điểm đầu/đích không thể là điểm ghé.";
  else {
    const auto found = find(state.via.begin(), state.via.end(), vertex);
    if (found != state.via.end()) state.via.erase(found);
    else if (state.via.size() >= static_cast<size_t>(MAX_VIA))
      state.message = "Chỉ được chọn tối đa 5 điểm ghé.";
    else
      state.via.push_back(vertex);
  }
}

bool toolbar_click(AppState& state, int x, int y) {
  for (const ToolbarItem& item : toolbar_items()) {
    if (!item.bounds.contains(x, y)) continue;
    state.mode = item.mode;
    if (item.mode == GuiMode::demo && !state.itinerary)
      state.message = "Hãy tìm lộ trình trước";
    return true;
  }
  if (RESET_BUTTON.contains(x, y)) {
    clear_route(state);
    state.selected_place = -1;
    return true;
  }
  return false;
}

void load_data_source(AppState& state, const DataSource& source) {
  try {
    state.graph = source.nodes_file.empty()
                      ? load_edges_only(source.edges_file)
                      : load_graph(source.nodes_file, source.edges_file);
    state.edges_file = source.edges_file;
    state.nodes_file = source.nodes_file;
    clear_route(state);
    state.selected_place = -1;
    state.place_page = 0;
    clearmouseclick(WM_LBUTTONDOWN);
  } catch (const GraphError& error) {
    state.message = error.what();
  }
}

void content_click(AppState& state, int x, int y) {
  if (state.mode == GuiMode::data) {
    int row_y = 121;
    for (const DataSource& source : state.data_sources) {
      if (Rect{PANEL_LEFT + 12, row_y - 4, WINDOW_WIDTH - 28, row_y + 22}
              .contains(x, y)) {
        load_data_source(state, source);
        return;
      }
      row_y += 30;
    }
  } else if (state.mode == GuiMode::places) {
    if (PAGE_PREVIOUS.contains(x, y)) {
      if (state.place_page > 0) --state.place_page;
      return;
    }
    if (PAGE_NEXT.contains(x, y)) {
      const size_t pages = max<size_t>(1, (state.graph.nodes.size() +
                                           PLACE_ROWS - 1) / PLACE_ROWS);
      if (state.place_page + 1 < pages) ++state.place_page;
      return;
    }
    int row_y = 116;
    const size_t begin = state.place_page * PLACE_ROWS;
    const size_t end = min(state.graph.nodes.size(), begin + PLACE_ROWS);
    for (size_t i = begin; i < end; ++i) {
      if (Rect{PANEL_LEFT + 12, row_y - 3, WINDOW_WIDTH - 28, row_y + 22}
              .contains(x, y)) {
        state.selected_place = static_cast<int>(i);
        return;
      }
      row_y += 27;
    }
    const int vertex = pick_node(state.graph, x, y);
    if (vertex >= 0) state.selected_place = vertex;
  } else if (state.mode == GuiMode::route) {
    if (COMPUTE_BUTTON.contains(x, y)) compute_route(state);
    else if (CLEAR_BUTTON.contains(x, y)) clear_route(state);
    else {
      const int vertex = pick_node(state.graph, x, y);
      if (vertex >= 0) select_route_node(state, vertex);
    }
  } else if (state.itinerary) {
    const size_t count = demo_frame_count(*state.itinerary, state.trace);
    if (PREVIOUS_BUTTON.contains(x, y) && state.demo_frame > 0)
      --state.demo_frame;
    else if (NEXT_BUTTON.contains(x, y) && state.demo_frame + 1 < count)
      ++state.demo_frame;
    else if (SKIP_BUTTON.contains(x, y))
      state.demo_frame = count - 1;
  }
}

void apply_launch_selection(AppState& state, const GuiLaunch& launch) {
  if (launch.from.empty() && launch.to.empty() && launch.via.empty()) return;
  state.source = state.graph.idOf(launch.from);
  state.target = state.graph.idOf(launch.to);
  for (const string& code : launch.via) state.via.push_back(state.graph.idOf(code));
  compute_route(state);
}

}  // namespace

void run_gui(Graph& graph, string& edges_file, string& nodes_file,
             const GuiLaunch& launch) {
  AppState state;
  state.graph = graph;
  state.edges_file = edges_file;
  state.nodes_file = nodes_file;
  state.data_sources = discover_data_sources("data");
  state.mode = launch.mode;
  apply_launch_selection(state, launch);

  open_graphics(true);
  draw_app(state, -1, -1);
  if (!launch.snapshot_file.empty()) {
    save_graphics(launch.snapshot_file);
    close_graphics();
    graph = move(state.graph);
    edges_file = move(state.edges_file);
    nodes_file = move(state.nodes_file);
    return;
  }

  int old_hover_x = -1;
  int old_hover_y = -1;
  int old_hover_id = -1;
  while (!gfx_window_closed()) {
    bool redraw = gfx_consume_resized();
    if (ismouseclick(WM_LBUTTONDOWN)) {
      int x = -1;
      int y = -1;
      getmouseclick(WM_LBUTTONDOWN, x, y);
      if (EXIT_BUTTON.contains(x, y)) break;
      if (!toolbar_click(state, x, y)) content_click(state, x, y);
      redraw = true;
    }
    if (kbhit()) {
      const int key = getch();
      if (key == 27) break;
      if (key == 'r' || key == 'R') {
        clear_route(state);
        redraw = true;
      } else if (state.mode == GuiMode::demo && state.itinerary) {
        const size_t count = demo_frame_count(*state.itinerary, state.trace);
        if ((key == ' ' || key == 13) && state.demo_frame + 1 < count) {
          ++state.demo_frame;
          redraw = true;
        }
      }
    }
    const int hover_x = mousex();
    const int hover_y = mousey();
    const int current_hover_id = hover_id(state, hover_x, hover_y);
    if (current_hover_id != old_hover_id) {
      old_hover_x = hover_x;
      old_hover_y = hover_y;
      old_hover_id = current_hover_id;
      redraw = true;
    }
    if (redraw) draw_app(state, old_hover_x, old_hover_y);
    delay(15);
  }
  close_graphics();
  graph = move(state.graph);
  edges_file = move(state.edges_file);
  nodes_file = move(state.nodes_file);
}

}  // namespace route

#endif
