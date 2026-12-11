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

void open_graphics(bool double_buffered = false);
void close_graphics();
void draw_graph(const Graph& graph,
                const GraphHighlight& highlight = GraphHighlight{});
bool animate_dijkstra(const Graph& graph, const DijkstraResult& run,
                      int source);
void show_permutations(const Graph& graph, const PlanTrace& trace,
                       const vector<int>& best);
void animate_route(const Graph& graph, const Itinerary& itinerary);
void save_graphics(const string& filename);

}  // namespace route

#endif
