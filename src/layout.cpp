#include "layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

using namespace std;

namespace route {
namespace {

double next_position(uint32_t& state) {
  state = state * UINT32_C(1664525) + UINT32_C(1013904223);
  return 5.0 + 90.0 * static_cast<double>(state) /
                   static_cast<double>(numeric_limits<uint32_t>::max());
}

void normalise_axis(Graph& graph, bool x_axis) {
  double minimum = numeric_limits<double>::infinity();
  double maximum = -numeric_limits<double>::infinity();
  for (const Node& node : graph.nodes) {
    const double value = x_axis ? node.x : node.y;
    minimum = min(minimum, value);
    maximum = max(maximum, value);
  }
  const double span = maximum - minimum;
  if (!isfinite(span) || span <= 1e-12) {
    for (Node& node : graph.nodes) {
      (x_axis ? node.x : node.y) = 50.0;
    }
    return;
  }
  for (Node& node : graph.nodes) {
    double& value = x_axis ? node.x : node.y;
    value = 5.0 + 90.0 * (value - minimum) / span;
    value = max(5.0, min(95.0, value));
  }
}

}  // namespace

void auto_layout(Graph& graph, unsigned seed) {
  const size_t count = graph.nodes.size();
  if (count == 0) return;

  uint32_t state = static_cast<uint32_t>(seed);
  for (Node& node : graph.nodes) {
    node.x = next_position(state);
    node.y = next_position(state);
  }
  if (count == 1) {
    graph.nodes[0].x = 50.0;
    graph.nodes[0].y = 50.0;
    return;
  }

  constexpr int iterations = 500;
  constexpr double epsilon = 1e-9;
  const double ideal = sqrt(8100.0 / static_cast<double>(count));
  vector<double> dx(count), dy(count);
  for (int iteration = 0; iteration < iterations; ++iteration) {
    fill(dx.begin(), dx.end(), 0.0);
    fill(dy.begin(), dy.end(), 0.0);
    for (size_t u = 0; u < count; ++u) {
      for (size_t v = u + 1; v < count; ++v) {
        double delta_x = graph.nodes[u].x - graph.nodes[v].x;
        double delta_y = graph.nodes[u].y - graph.nodes[v].y;
        double distance = hypot(delta_x, delta_y);
        if (distance < epsilon) {
          delta_x = ((u + v) % 2 == 0) ? epsilon : -epsilon;
          delta_y = ((u * 3 + v) % 2 == 0) ? epsilon : -epsilon;
          distance = hypot(delta_x, delta_y);
        }
        const double force = ideal * ideal / distance;
        const double force_x = delta_x / distance * force;
        const double force_y = delta_y / distance * force;
        dx[u] += force_x;
        dy[u] += force_y;
        dx[v] -= force_x;
        dy[v] -= force_y;
      }
    }
    for (size_t u = 0; u < count; ++u) {
      for (const auto& edge : graph.adj[u]) {
        const size_t v = static_cast<size_t>(edge.first);
        if (v <= u || v >= count) continue;
        const double delta_x = graph.nodes[u].x - graph.nodes[v].x;
        const double delta_y = graph.nodes[u].y - graph.nodes[v].y;
        const double distance = max(epsilon, hypot(delta_x, delta_y));
        const double force = distance * distance / ideal;
        const double force_x = delta_x / distance * force;
        const double force_y = delta_y / distance * force;
        dx[u] -= force_x;
        dy[u] -= force_y;
        dx[v] += force_x;
        dy[v] += force_y;
      }
    }
    const double temperature =
        10.0 * static_cast<double>(iterations - iteration) / iterations;
    for (size_t i = 0; i < count; ++i) {
      const double displacement = hypot(dx[i], dy[i]);
      if (displacement > epsilon) {
        const double step = min(displacement, temperature) / displacement;
        graph.nodes[i].x += dx[i] * step;
        graph.nodes[i].y += dy[i] * step;
      }
      graph.nodes[i].x = max(-1000.0, min(1000.0, graph.nodes[i].x));
      graph.nodes[i].y = max(-1000.0, min(1000.0, graph.nodes[i].y));
    }
  }
  normalise_axis(graph, true);
  normalise_axis(graph, false);
}

}  // namespace route
