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
constexpr int TOOLBAR_BOTTOM = 49;
constexpr int GRAPH_LEFT = 35;
constexpr int GRAPH_TOP = 45;
constexpr int GRAPH_RIGHT = 760;
constexpr int GRAPH_BOTTOM = 650;
constexpr int PANEL_LEFT = 790;
constexpr int NODE_RADIUS = 16;
constexpr int BACKGROUND = COLOR(250, 250, 250);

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
      {GuiMode::data, "Dữ liệu", {8, 7, 111, 41}},
      {GuiMode::places, "Địa điểm", {119, 7, 232, 41}},
      {GuiMode::route, "Tìm lộ trình", {240, 7, 389, 41}},
      {GuiMode::demo, "Minh họa", {397, 7, 506, 41}}};
  return items;
}

const Rect RESET_BUTTON{514, 7, 613, 41};
const Rect EXIT_BUTTON{621, 7, 704, 41};
const Rect COMPUTE_BUTTON{806, 573, 945, 608};
const Rect CLEAR_BUTTON{953, 573, 1082, 608};
const Rect PREVIOUS_BUTTON{802, 671, 886, 706};
const Rect NEXT_BUTTON{892, 671, 981, 706};
const Rect SKIP_BUTTON{987, 671, 1088, 706};
const Rect PAGE_PREVIOUS{822, 665, 902, 700};
const Rect PAGE_NEXT{968, 665, 1048, 700};

void text_at(int x, int y, const string& text) {
  outtextxy(x, y, const_cast<char*>(text.c_str()));
}

void reset_text() {
  settextstyle(DEFAULT_FONT, 0, 1);
  settextjustify(LEFT_TEXT, TOP_TEXT);
}

void draw_button(const Rect& bounds, const string& label, bool active,
                 bool hovered = false) {
  const int fill = active ? COLOR(45, 105, 175)
                          : hovered ? COLOR(220, 233, 248) : WHITE;
  setfillstyle(SOLID_FILL, fill);
  setcolor(active ? COLOR(30, 80, 145) : COLOR(150, 165, 185));
  bar(bounds.left, bounds.top, bounds.right, bounds.bottom);
  rectangle(bounds.left, bounds.top, bounds.right, bounds.bottom);
  setcolor(active ? WHITE : COLOR(35, 60, 95));
  settextjustify(CENTER_TEXT, CENTER_TEXT);
  text_at((bounds.left + bounds.right) / 2,
          (bounds.top + bounds.bottom) / 2, label);
  reset_text();
}

void draw_toolbar(GuiMode mode, int hover_x, int hover_y) {
  setfillstyle(SOLID_FILL, COLOR(237, 242, 249));
  bar(0, 0, WINDOW_WIDTH, TOOLBAR_BOTTOM);
  setcolor(COLOR(175, 188, 205));
  line(0, TOOLBAR_BOTTOM, WINDOW_WIDTH, TOOLBAR_BOTTOM);
  for (const ToolbarItem& item : toolbar_items())
    draw_button(item.bounds, item.label, item.mode == mode,
                item.bounds.contains(hover_x, hover_y));
  draw_button(RESET_BUTTON, "Đặt lại", false,
              RESET_BUTTON.contains(hover_x, hover_y));
  draw_button(EXIT_BUTTON, "Thoát", false,
              EXIT_BUTTON.contains(hover_x, hover_y));
  setcolor(COLOR(80, 90, 105));
  text_at(732, 17, "DIGP");
}

void draw_panel(const string& title) {
  setfillstyle(SOLID_FILL, COLOR(245, 248, 252));
  bar(PANEL_LEFT, TOOLBAR_BOTTOM + 1, WINDOW_WIDTH, WINDOW_HEIGHT);
  setcolor(COLOR(190, 198, 210));
  line(PANEL_LEFT, TOOLBAR_BOTTOM, PANEL_LEFT, WINDOW_HEIGHT);
  setcolor(COLOR(25, 55, 95));
  settextstyle(DEFAULT_FONT, 0, 2);
  text_at(PANEL_LEFT + 16, 60, title);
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
      fill = LIGHTGREEN;
      outline = GREEN;
    } else if (static_cast<int>(i) == target) {
      fill = LIGHTRED;
      outline = RED;
    }
    setfillstyle(SOLID_FILL, fill);
    setcolor(outline);
    setlinestyle(SOLID_LINE, 0, static_cast<int>(i) == selected ? 4 : 2);
    fillellipse(point.first, point.second, NODE_RADIUS, NODE_RADIUS);
    if (is_via) {
      setcolor(COLOR(255, 135, 0));
      setlinestyle(SOLID_LINE, 0, 3);
      circle(point.first, point.second, NODE_RADIUS + 5);
    }
    setcolor(BLACK);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    text_at(point.first, point.second, graph.nodes[i].id);
    reset_text();
  }
  setlinestyle(SOLID_LINE, 0, 1);
}

void draw_graph_area(const Graph& graph, int selected, int source, int target,
                     const vector<int>& via,
                     const optional<Itinerary>& itinerary) {
  setfillstyle(SOLID_FILL, BACKGROUND);
  bar(0, TOOLBAR_BOTTOM + 1, PANEL_LEFT - 1, WINDOW_HEIGHT);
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
      setcolor(route_edge ? RED : incident ? COLOR(235, 135, 20)
                                           : COLOR(170, 176, 185));
      setlinestyle(SOLID_LINE, 0, route_edge ? 4 : incident ? 3 : 1);
      const auto from = node_point(graph, mapping, static_cast<int>(u));
      const auto to = node_point(graph, mapping, v);
      line(from.first, from.second, to.first, to.second);
      const string weight = short_cost(edge.second);
      const int x = (from.first + to.first) / 2;
      const int y = (from.second + to.second) / 2;
      setfillstyle(SOLID_FILL, BACKGROUND);
      bar(x - 14, y - 8, x + 14, y + 8);
      setcolor(route_edge ? RED : COLOR(75, 80, 90));
      settextjustify(CENTER_TEXT, CENTER_TEXT);
      text_at(x, y, weight);
      reset_text();
    }
  }
  setlinestyle(SOLID_LINE, 0, 1);

  for (size_t i = 0; i < graph.nodes.size(); ++i) {
    const auto point = node_point(graph, mapping, static_cast<int>(i));
    int fill = WHITE;
    int outline = COLOR(45, 55, 70);
    if (static_cast<int>(i) == source) {
      fill = LIGHTGREEN;
      outline = GREEN;
    } else if (static_cast<int>(i) == target) {
      fill = LIGHTRED;
      outline = RED;
    } else if (find(via.begin(), via.end(), static_cast<int>(i)) != via.end()) {
      fill = COLOR(255, 238, 185);
      outline = COLOR(235, 135, 20);
    } else if (static_cast<int>(i) == selected) {
      fill = COLOR(255, 238, 185);
      outline = COLOR(235, 135, 20);
    }
    setfillstyle(SOLID_FILL, fill);
    setcolor(outline);
    setlinestyle(SOLID_LINE, 0, static_cast<int>(i) == selected ? 4 : 2);
    fillellipse(point.first, point.second, NODE_RADIUS, NODE_RADIUS);
    setcolor(BLACK);
    settextjustify(CENTER_TEXT, CENTER_TEXT);
    text_at(point.first, point.second, graph.nodes[i].id);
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
  text_at(PANEL_LEFT + 16, 91, "Chọn bộ dữ liệu trong data/:");
  int y = 121;
  for (const DataSource& source : state.data_sources) {
    const bool active = filesystem::path(source.edges_file).filename() ==
                        filesystem::path(state.edges_file).filename();
    if (active) {
      setfillstyle(SOLID_FILL, COLOR(220, 235, 252));
      bar(PANEL_LEFT + 8, y - 4, WINDOW_WIDTH - 10, y + 22);
    }
    setcolor(active ? COLOR(25, 85, 155) : COLOR(55, 65, 80));
    text_at(PANEL_LEFT + 18, y, (active ? "● " : "  ") + source.name);
    y += 30;
  }
  setcolor(COLOR(25, 55, 95));
  text_at(PANEL_LEFT + 16, 570, "Đang dùng: " + state.edges_file);
  text_at(PANEL_LEFT + 16, 596,
          "Số đỉnh: " + to_string(state.graph.nodes.size()));
  text_at(PANEL_LEFT + 16, 620,
          "Số cạnh: " + to_string(edge_count(state.graph)));
  if (!state.message.empty()) {
    setcolor(COLOR(180, 35, 35));
    text_at(PANEL_LEFT + 16, 646, state.message);
  }
}

constexpr size_t PLACE_ROWS = 20;

void draw_places_panel(const AppState& state, int hover_x, int hover_y) {
  draw_panel("Địa điểm");
  setcolor(COLOR(70, 75, 85));
  text_at(PANEL_LEFT + 16, 91, "Mã / tên / bậc");
  const size_t begin = state.place_page * PLACE_ROWS;
  const size_t end = min(state.graph.nodes.size(), begin + PLACE_ROWS);
  int y = 116;
  for (size_t i = begin; i < end; ++i) {
    const Rect row{PANEL_LEFT + 7, y - 3, WINDOW_WIDTH - 9, y + 22};
    const bool active = static_cast<int>(i) == state.selected_place;
    if (active || row.contains(hover_x, hover_y)) {
      setfillstyle(SOLID_FILL, active ? COLOR(255, 235, 190)
                                     : COLOR(229, 238, 249));
      bar(row.left, row.top, row.right, row.bottom);
    }
    const Node& node = state.graph.nodes[i];
    string label = node.id;
    if (!node.name.empty() && node.name != node.id) label += " - " + node.name;
    label += "  (" + to_string(state.graph.adj[i].size()) + ")";
    setcolor(active ? COLOR(165, 85, 0) : COLOR(55, 65, 80));
    text_at(PANEL_LEFT + 14, y, label);
    y += 27;
  }
  const size_t pages = max<size_t>(1, (state.graph.nodes.size() + PLACE_ROWS - 1) /
                                        PLACE_ROWS);
  draw_button(PAGE_PREVIOUS, "◀", false,
              PAGE_PREVIOUS.contains(hover_x, hover_y));
  draw_button(PAGE_NEXT, "▶", false, PAGE_NEXT.contains(hover_x, hover_y));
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
  setcolor(COLOR(55, 65, 80));
  text_at(PANEL_LEFT + 16, 92, "Lựa chọn:");
  text_at(PANEL_LEFT + 20, 114, "Bắt đầu: " + node_name(state, state.source));
  text_at(PANEL_LEFT + 20, 136, "Đích: " + node_name(state, state.target));
  string via_text = "Điểm ghé: ";
  if (state.via.empty()) via_text += "—";
  for (size_t i = 0; i < state.via.size(); ++i) {
    if (i != 0) via_text += ", ";
    via_text += node_name(state, state.via[i]);
  }
  text_at(PANEL_LEFT + 20, 158, via_text);

  if (state.itinerary) {
    const vector<long long> costs = gui_leg_costs(state);
    setcolor(COLOR(25, 55, 95));
    text_at(PANEL_LEFT + 16, 184, "Các chặng:");
    int y = 206;
    setcolor(COLOR(55, 65, 80));
    for (size_t i = 1; i < state.itinerary->order.size(); ++i) {
      text_at(PANEL_LEFT + 20, y,
              to_string(i) + ". " +
                  node_name(state, state.itinerary->order[i - 1]) + " → " +
                  node_name(state, state.itinerary->order[i]) + "  " +
                  (i - 1 < costs.size() ? format_vnd(costs[i - 1]) : "?") +
                  " đồng");
      y += 21;
    }

    y += 4;
    setcolor(COLOR(25, 55, 95));
    text_at(PANEL_LEFT + 16, y, "Dãy đỉnh đầy đủ:");
    y += 20;
    setcolor(COLOR(55, 65, 80));
    string line_text;
    for (const int vertex : state.itinerary->path) {
      const string token = (line_text.empty() ? "" : " → ") +
                           node_name(state, vertex);
      const string candidate = line_text + token;
      if (!line_text.empty() &&
          textwidth(const_cast<char*>(candidate.c_str())) >
              WINDOW_WIDTH - PANEL_LEFT - 38) {
        text_at(PANEL_LEFT + 20, y, line_text);
        y += 18;
        line_text = node_name(state, vertex);
      } else {
        line_text = candidate;
      }
    }
    if (!line_text.empty()) {
      text_at(PANEL_LEFT + 20, y, line_text);
      y += 22;
    }
    text_at(PANEL_LEFT + 20, y, "Số cạnh: " +
        to_string(state.itinerary->path.empty()
                      ? 0 : state.itinerary->path.size() - 1));
    y += 20;
    text_at(PANEL_LEFT + 20, y,
            "Đơn vị trên cạnh: " + gui_edge_unit(state.graph));
    y += 28;
    setcolor(COLOR(180, 35, 35));
    settextstyle(DEFAULT_FONT, 0, 2);
    text_at(PANEL_LEFT + 18, y,
            "Tổng: " + format_vnd(state.itinerary->cost) + " đồng");
    reset_text();
  }
  if (!state.message.empty()) {
    setcolor(COLOR(180, 35, 35));
    text_at(PANEL_LEFT + 16, 510, state.message);
  }
  draw_button(COMPUTE_BUTTON, "Tính lộ trình", false,
              COMPUTE_BUTTON.contains(hover_x, hover_y));
  draw_button(CLEAR_BUTTON, "Xóa chọn", false,
              CLEAR_BUTTON.contains(hover_x, hover_y));
  setcolor(DARKGRAY);
  text_at(PANEL_LEFT + 16, 630, "R: đặt lại    Esc: về console");
}

void draw_demo_controls(const AppState& state, int hover_x, int hover_y) {
  if (!state.itinerary) {
    draw_panel("Minh họa");
    setcolor(COLOR(180, 35, 35));
    text_at(PANEL_LEFT + 18, 102, "Hãy tìm lộ trình trước");
    return;
  }
  setfillstyle(SOLID_FILL, COLOR(237, 242, 249));
  bar(PANEL_LEFT, 660, WINDOW_WIDTH, WINDOW_HEIGHT);
  setcolor(COLOR(175, 188, 205));
  line(PANEL_LEFT, 660, WINDOW_WIDTH, 660);
  draw_button(PREVIOUS_BUTTON, "◀ Trước", false,
              PREVIOUS_BUTTON.contains(hover_x, hover_y));
  draw_button(NEXT_BUTTON, "Tiếp ▶", false,
              NEXT_BUTTON.contains(hover_x, hover_y));
  draw_button(SKIP_BUTTON, "Bỏ qua", false,
              SKIP_BUTTON.contains(hover_x, hover_y));
  setcolor(COLOR(70, 75, 85));
  text_at(716, 681, to_string(state.demo_frame + 1) + "/" +
                         to_string(demo_frame_count(*state.itinerary, state.trace)));
}

void draw_app(const AppState& state, int hover_x, int hover_y) {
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
      if (Rect{PANEL_LEFT + 7, row_y - 4, WINDOW_WIDTH - 9, row_y + 22}
              .contains(x, y))
        return 1000 + static_cast<int>(i);
      row_y += 30;
    }
  } else if (state.mode == GuiMode::places) {
    if (PAGE_PREVIOUS.contains(x, y)) return 30;
    if (PAGE_NEXT.contains(x, y)) return 31;
    int row_y = 116;
    const size_t begin = state.place_page * PLACE_ROWS;
    const size_t end = min(state.graph.nodes.size(), begin + PLACE_ROWS);
    for (size_t i = begin; i < end; ++i) {
      if (Rect{PANEL_LEFT + 7, row_y - 3, WINDOW_WIDTH - 9, row_y + 22}
              .contains(x, y))
        return 2000 + static_cast<int>(i);
      row_y += 27;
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
      if (Rect{PANEL_LEFT + 7, row_y - 4, WINDOW_WIDTH - 9, row_y + 22}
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
      if (Rect{PANEL_LEFT + 7, row_y - 3, WINDOW_WIDTH - 9, row_y + 22}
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
    bool redraw = false;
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
