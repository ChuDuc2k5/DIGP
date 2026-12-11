#include "layout.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace route {
namespace {

double next_position(std::uint32_t& state) {
  state = state * UINT32_C(1664525) + UINT32_C(1013904223);
  return 5.0 + 90.0 * static_cast<double>(state) /
                   static_cast<double>(std::numeric_limits<std::uint32_t>::max());
}

void normalise_axis(Graph& graph, bool x_axis) {
  double minimum = std::numeric_limits<double>::infinity();
  double maximum = -std::numeric_limits<double>::infinity();
  for (const Node& node : graph.nodes) {
    const double value = x_axis ? node.x : node.y;
    minimum = std::min(minimum, value);
    maximum = std::max(maximum, value);
  }
  const double span = maximum - minimum;
  if (!std::isfinite(span) || span <= 1e-12) {
    for (Node& node : graph.nodes) {
      (x_axis ? node.x : node.y) = 50.0;
    }
    return;
  }
  for (Node& node : graph.nodes) {
    double& value = x_axis ? node.x : node.y;
    value = 5.0 + 90.0 * (value - minimum) / span;
    value = std::max(5.0, std::min(95.0, value));
  }
}

}  // namespace

void auto_layout(Graph& graph, unsigned seed) {
  const std::size_t count = graph.nodes.size();
  if (count == 0) return;

  std::uint32_t state = static_cast<std::uint32_t>(seed);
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
  const double ideal = std::sqrt(8100.0 / static_cast<double>(count));
  std::vector<double> dx(count), dy(count);
  for (int iteration = 0; iteration < iterations; ++iteration) {
    std::fill(dx.begin(), dx.end(), 0.0);
    std::fill(dy.begin(), dy.end(), 0.0);
    for (std::size_t u = 0; u < count; ++u) {
      for (std::size_t v = u + 1; v < count; ++v) {
        double delta_x = graph.nodes[u].x - graph.nodes[v].x;
        double delta_y = graph.nodes[u].y - graph.nodes[v].y;
        double distance = std::hypot(delta_x, delta_y);
        if (distance < epsilon) {
          delta_x = ((u + v) % 2 == 0) ? epsilon : -epsilon;
          delta_y = ((u * 3 + v) % 2 == 0) ? epsilon : -epsilon;
          distance = std::hypot(delta_x, delta_y);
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
    for (std::size_t u = 0; u < count; ++u) {
      for (const auto& edge : graph.adj[u]) {
        const std::size_t v = static_cast<std::size_t>(edge.first);
        if (v <= u || v >= count) continue;
        const double delta_x = graph.nodes[u].x - graph.nodes[v].x;
        const double delta_y = graph.nodes[u].y - graph.nodes[v].y;
        const double distance = std::max(epsilon, std::hypot(delta_x, delta_y));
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
    for (std::size_t i = 0; i < count; ++i) {
      const double displacement = std::hypot(dx[i], dy[i]);
      if (displacement > epsilon) {
        const double step = std::min(displacement, temperature) / displacement;
        graph.nodes[i].x += dx[i] * step;
        graph.nodes[i].y += dy[i] * step;
      }
      graph.nodes[i].x = std::max(-1000.0, std::min(1000.0, graph.nodes[i].x));
      graph.nodes[i].y = std::max(-1000.0, std::min(1000.0, graph.nodes[i].y));
    }
  }
  normalise_axis(graph, true);
  normalise_axis(graph, false);
}

}  // namespace route
