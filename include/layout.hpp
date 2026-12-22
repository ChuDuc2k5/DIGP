#pragma once

#include "graph.hpp"

using namespace std;

namespace route {

void auto_layout(Graph& graph, unsigned seed = 23110016,
                 int attempts = 8);
size_t layout_crossing_count(const Graph& graph);

}  // namespace route
