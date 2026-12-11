#pragma once

#include "graph.hpp"
#include "planner.hpp"

#include <cstddef>
#include <iosfwd>
#include <string>
#include <vector>

namespace route {

std::size_t display_width(const std::string& text);

void print_itinerary(std::ostream& os, const Graph& g,
                     const Itinerary& itinerary);
void print_dijkstra_table(std::ostream& os, const Graph& g,
                          const DijkstraResult& run, int source);
void print_distance_matrix(std::ostream& os, const Graph& g,
                           const PlanTrace& trace);
void print_permutations(std::ostream& os, const Graph& g,
                        const PlanTrace& trace,
                        const std::vector<int>& best_order);
void print_graph_summary(std::ostream& os, const Graph& g);

}  // namespace route
