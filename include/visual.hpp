#pragma once

#if defined(_WIN32) && defined(DIGP_GRAPHICS)

#include "graph.hpp"
#include "planner.hpp"

#include <string>
#include <vector>

using namespace std;

namespace route {

struct GraphHighlight {
  vector<bool> settled;
  vector<long long> dist;
  vector<int> prev;
};

enum class SnapshotView { route, dijkstra, perm, matrix };

void open_graphics(bool double_buffered = true);
void close_graphics();
void present_graphics();
void draw_graph(const Graph& graph,
                const GraphHighlight& highlight = GraphHighlight{});
void draw_gui_route_map(const Graph& graph,
                        const Itinerary* itinerary = nullptr);
bool animate_dijkstra(const Graph& graph, const DijkstraResult& run,
                      int source);
bool show_permutations(const Graph& graph, const PlanTrace& trace,
                       const vector<int>& best);
bool show_distance_matrix(const Graph& graph, const PlanTrace& trace);
bool animate_route(const Graph& graph, const Itinerary& itinerary);
void draw_snapshot(const Graph& graph, const Itinerary& itinerary,
                   const PlanTrace& trace, SnapshotView view);
size_t demo_frame_count(const Itinerary& itinerary, const PlanTrace& trace);
void draw_demo_frame(const Graph& graph, const Itinerary& itinerary,
                     const PlanTrace& trace, size_t frame);
void select_route_in_window(const Graph& graph);
void save_graphics(const string& filename);

}  // namespace route

#endif
