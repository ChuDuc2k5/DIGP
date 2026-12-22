#pragma once

#if defined(_WIN32) && defined(DIGP_GRAPHICS)

#include "graph.hpp"

#include <string>
#include <vector>

using namespace std;

namespace route {

enum class GuiMode { data, places, route, demo };

struct GuiLaunch {
  GuiMode mode = GuiMode::route;
  string snapshot_file;
  string from;
  string to;
  vector<string> via;
};

void run_gui(Graph& graph, string& edges_file, string& nodes_file,
             const GuiLaunch& launch = GuiLaunch{});

}  // namespace route

#endif
