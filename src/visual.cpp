#if defined(_WIN32) && defined(DIGP_GRAPHICS)

#include "visual.hpp"

#include "format.hpp"
#include "graphics.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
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

void text_at(int x, int y, string value) {
  outtextxy(x, y, value.data());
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

void draw_legend() {
  const int y = 682;
  reset_text();
  const vector<pair<int, string>> entries = {
      {LIGHTGREEN, "Đã chốt"}, {YELLOW, "Biên"},
      {WHITE, "Chưa tới"}, {LIGHTBLUE, "Cây prev"}};
  int x = 35;
  for (const auto& entry : entries) {
    setfillstyle(SOLID_FILL, entry.first);
    setcolor(DARKGRAY);
    fillellipse(x, y + 7, 6, 6);
    setcolor(BLACK);
    text_at(x + 11, y, entry.second);
    string label = entry.second;
    x += 58 + textwidth(label.data());
  }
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
      const string distance =
          i < highlight.dist.size() ? short_cost(highlight.dist[i]) : "∞";
      text_at(map_x(node), map_y(node) + NODE_RADIUS + 3, distance);
    }
    reset_text();
  }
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
  if (!itinerary.order.empty()) {
    const Node& source = graph.nodes[static_cast<size_t>(itinerary.order.front())];
    const Node& target = graph.nodes[static_cast<size_t>(itinerary.order.back())];
    setcolor(COLOR(160, 35, 35));
    text_at(map_x(source) - 25, map_y(source) - 35, "s");
    text_at(map_x(target) + 20, map_y(target) - 35, "t");
  }
}

bool wait_step() {
  if (hidden_mode()) return true;
  while (true) {
    const int key = getch();
    if (key == 27) return false;
    if (key == ' ' || key == 13) return true;
  }
}

}  // namespace

void open_graphics(bool double_buffered) {
  if (graphics_open) return;
  initwindow(WINDOW_WIDTH, WINDOW_HEIGHT, "DIGP - Minh họa lộ trình", 80, 40,
             double_buffered, true);
  setbkcolor(COLOR(250, 250, 250));
  graphics_open = true;
}

void close_graphics() {
  if (!graphics_open) return;
  closegraph();
  graphics_open = false;
}

void draw_graph(const Graph& graph, const GraphHighlight& highlight) {
  open_graphics();
  cleardevice();
  reset_text();
  for (size_t u = 0; u < graph.adj.size(); ++u) {
    for (const auto& [v, weight] : graph.adj[u]) {
      if (v < 0 || static_cast<size_t>(v) <= u) continue;
      const bool tree = tree_edge(highlight, static_cast<int>(u), v);
      setcolor(tree ? LIGHTBLUE : COLOR(165, 170, 178));
      setlinestyle(SOLID_LINE, 0, tree ? 3 : 1);
      const Node& from = graph.nodes[u];
      const Node& to = graph.nodes[static_cast<size_t>(v)];
      const int x1 = map_x(from);
      const int y1 = map_y(from);
      const int x2 = map_x(to);
      const int y2 = map_y(to);
      line(x1, y1, x2, y2);
      setfillstyle(SOLID_FILL, COLOR(250, 250, 250));
      bar((x1 + x2) / 2 - 13, (y1 + y2) / 2 - 9,
          (x1 + x2) / 2 + 14, (y1 + y2) / 2 + 8);
      setcolor(COLOR(80, 85, 95));
      settextjustify(CENTER_TEXT, CENTER_TEXT);
      text_at((x1 + x2) / 2, (y1 + y2) / 2, short_cost(weight));
      reset_text();
    }
  }
  draw_nodes(graph, highlight);
  draw_legend();
  draw_panel_frame("Thông tin");
  setcolor(COLOR(65, 70, 80));
  text_at(PANEL_LEFT + 18, 58, "Chi phí cạnh: nghìn đồng");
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
    draw_graph(graph, {settled, step.dist, step.prev});
    const string settled_name =
        step.settled >= 0 ? graph.nodes[static_cast<size_t>(step.settled)].id
                          : "?";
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

void show_permutations(const Graph& graph, const PlanTrace& trace,
                       const vector<int>& best) {
  constexpr size_t items_per_page = 14;
  const size_t page_count =
      max<size_t>(1, (trace.permutations.size() + items_per_page - 1) /
                         items_per_page);
  for (size_t page = 0; page < page_count; ++page) {
    draw_graph(graph);
    draw_panel_frame("Các hoán vị");
    reset_text();
    setcolor(DARKGRAY);
    text_at(PANEL_LEFT + 205, 22,
            to_string(page + 1) + "/" + to_string(page_count));
    int y = 58;
    const size_t end = min(trace.permutations.size(),
                           (page + 1) * items_per_page);
    for (size_t i = page * items_per_page; i < end; ++i) {
      const PermutationEval& item = trace.permutations[i];
      const bool winner = item.order == best;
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
    if (!wait_step()) break;
  }
}

void animate_route(const Graph& graph, const Itinerary& itinerary) {
  const size_t edges = itinerary.path.empty() ? 0 : itinerary.path.size() - 1;
  vector<size_t> leg_ends;
  vector<long long> leg_costs;
  size_t cursor = 0;
  for (size_t leg = 1; leg < itinerary.order.size(); ++leg) {
    size_t end = cursor;
    while (end + 1 < itinerary.path.size() &&
           itinerary.path[end] != itinerary.order[leg])
      ++end;
    if (end < itinerary.path.size() &&
        itinerary.path[end] != itinerary.order[leg])
      ++end;
    end = min(end, edges);
    vector<int> leg_path(itinerary.path.begin() + static_cast<ptrdiff_t>(cursor),
                         itinerary.path.begin() + static_cast<ptrdiff_t>(end + 1));
    leg_ends.push_back(end);
    leg_costs.push_back(path_cost(graph, leg_path));
    cursor = end;
  }
  if (leg_ends.empty()) leg_ends.push_back(edges);
  const size_t first_leg = hidden_mode() ? leg_ends.size() - 1 : 0;
  for (size_t shown_leg = first_leg; shown_leg < leg_ends.size(); ++shown_leg) {
    draw_graph(graph);
    draw_route_edges(graph, itinerary.path, leg_ends[shown_leg]);
    draw_nodes(graph, {});
    draw_order_marks(graph, itinerary);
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
                  (i - 1 < leg_costs.size() ? format_vnd(leg_costs[i - 1])
                                            : "?") +
                  " đồng");
      y += 24;
    }
    setcolor(COLOR(180, 35, 35));
    settextstyle(DEFAULT_FONT, 0, 2);
    text_at(PANEL_LEFT + 18, y + 15,
            "Tổng: " + format_vnd(itinerary.cost) + " đồng");
    reset_text();
    if (hidden_mode()) break;
    if (shown_leg + 1 < leg_ends.size()) delay(450);
  }
  if (!hidden_mode()) wait_step();
}

void save_graphics(const string& filename) {
  writeimagefile(filename.c_str());
}

}  // namespace route

#endif
