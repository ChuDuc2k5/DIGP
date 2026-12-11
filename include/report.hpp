#pragma once

#include "graph.hpp"
#include "planner.hpp"

#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

using namespace std;

namespace route {

size_t display_width(const string& text);

void print_itinerary(ostream& os, const Graph& g,
                     const Itinerary& itinerary);
void print_dijkstra_table(ostream& os, const Graph& g,
                          const DijkstraResult& run, int source);
void print_distance_matrix(ostream& os, const Graph& g,
                           const PlanTrace& trace);
void print_permutations(ostream& os, const Graph& g,
                        const PlanTrace& trace,
                        const vector<int>& best_order);
void print_graph_summary(ostream& os, const Graph& g);

}  // namespace route
