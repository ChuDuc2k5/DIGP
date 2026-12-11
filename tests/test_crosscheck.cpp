#include "planner.hpp"
#include "test_framework.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

using namespace std;

namespace {

constexpr uint64_t CROSSCHECK_SEED = 23110016ULL;
constexpr long long ORACLE_INF = numeric_limits<long long>::max() / 4;

class Lcg {
 public:
  explicit Lcg(uint64_t seed) : state_(seed) {}

  uint32_t next() {
    state_ = state_ * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<uint32_t>(state_ >> 32);
  }

  int below(int bound) {
    return static_cast<int>(next() % static_cast<uint32_t>(bound));
  }

 private:
  uint64_t state_;
};

vector<route::Node> numbered_nodes(int count) {
  vector<route::Node> nodes;
  nodes.reserve(static_cast<size_t>(count));
  for (int vertex = 0; vertex < count; ++vertex) {
    const string id = "V" + to_string(vertex);
    nodes.push_back({id, id, static_cast<double>(vertex),
                     static_cast<double>(vertex % 3)});
  }
  return nodes;
}

route::Graph random_graph(int vertex_count, Lcg& random) {
  vector<tuple<string, string, long long>> edges;
  for (int u = 0; u < vertex_count; ++u) {
    for (int v = u + 1; v < vertex_count; ++v) {
      if (random.below(10) < 4) {
        edges.emplace_back("V" + to_string(u), "V" + to_string(v),
                           static_cast<long long>(random.below(10)) * 1000);
      }
    }
  }
  return route::make_graph(numbered_nodes(vertex_count), edges);
}

pair<int, int> distinct_endpoints(int vertex_count, Lcg& random) {
  const int source = random.below(vertex_count);
  int target = random.below(vertex_count - 1);
  if (target >= source) ++target;
  return {source, target};
}

vector<int> sample_required(int vertex_count, int source, int target,
                            int count, Lcg& random) {
  vector<int> candidates;
  for (int vertex = 0; vertex < vertex_count; ++vertex) {
    if (vertex != source && vertex != target) candidates.push_back(vertex);
  }
  for (int i = 0; i < count; ++i) {
    const int selected =
        i + random.below(static_cast<int>(candidates.size()) - i);
    swap(candidates[static_cast<size_t>(i)],
         candidates[static_cast<size_t>(selected)]);
  }
  candidates.resize(static_cast<size_t>(count));
  return candidates;
}

long long bellman_ford_oracle(const route::Graph& graph, int source,
                              int target, const vector<int>& required) {
  const int vertex_count = static_cast<int>(graph.nodes.size());
  const size_t mask_count = static_cast<size_t>(1) << required.size();
  const size_t state_count = static_cast<size_t>(vertex_count) * mask_count;
  vector<int> required_bit(static_cast<size_t>(vertex_count), -1);
  for (size_t bit = 0; bit < required.size(); ++bit)
    required_bit[static_cast<size_t>(required[bit])] = static_cast<int>(bit);

  size_t start_mask = 0;
  if (required_bit[static_cast<size_t>(source)] >= 0)
    start_mask |= static_cast<size_t>(1)
                  << required_bit[static_cast<size_t>(source)];

  vector<long long> dist(state_count, ORACLE_INF);
  dist[static_cast<size_t>(source) * mask_count + start_mask] = 0;

  for (size_t round = 0; round < state_count; ++round) {
    bool changed = false;
    for (int vertex = 0; vertex < vertex_count; ++vertex) {
      for (size_t mask = 0; mask < mask_count; ++mask) {
        const long long current =
            dist[static_cast<size_t>(vertex) * mask_count + mask];
        if (current == ORACLE_INF) continue;
        for (const auto& edge : graph.adj[static_cast<size_t>(vertex)]) {
          const int next_vertex = edge.first;
          const long long cost = edge.second;
          size_t next_mask = mask;
          const int bit = required_bit[static_cast<size_t>(next_vertex)];
          if (bit >= 0) next_mask |= static_cast<size_t>(1) << bit;
          const size_t next_state =
              static_cast<size_t>(next_vertex) * mask_count + next_mask;
          if (current <= ORACLE_INF - cost &&
              current + cost < dist[next_state]) {
            dist[next_state] = current + cost;
            changed = true;
          }
        }
      }
    }
    if (!changed) break;
  }

  return dist[static_cast<size_t>(target) * mask_count + mask_count - 1];
}

bool adjacent(const route::Graph& graph, int u, int v) {
  for (const auto& edge : graph.adj[static_cast<size_t>(u)]) {
    if (edge.first == v) return true;
  }
  return false;
}

void validate_path(const route::Graph& graph, int source, int target,
                   const vector<int>& required,
                   const route::Itinerary& itinerary) {
  CHECK(!itinerary.path.empty());
  CHECK_EQ(itinerary.path.front(), source);
  CHECK_EQ(itinerary.path.back(), target);
  for (const int vertex : itinerary.path) {
    CHECK(vertex >= 0);
    CHECK(vertex < static_cast<int>(graph.nodes.size()));
  }
  for (size_t i = 1; i < itinerary.path.size(); ++i)
    CHECK(adjacent(graph, itinerary.path[i - 1], itinerary.path[i]));
  for (const int required_vertex : required) {
    CHECK(find(itinerary.path.begin(), itinerary.path.end(), required_vertex) !=
          itinerary.path.end());
  }
  CHECK_EQ(route::path_cost(graph, itinerary.path), itinerary.cost);
}

bool crosscheck_query(const route::Graph& graph, int source, int target,
                      const vector<int>& required) {
  const long long expected =
      bellman_ford_oracle(graph, source, target, required);
  const optional<route::Itinerary> actual =
      route::plan(graph, source, target, required);
  if (actual.has_value())
    validate_path(graph, source, target, required, *actual);
  if (expected == ORACLE_INF) return !actual.has_value();
  if (!actual.has_value() || actual->cost != expected) return false;
  return true;
}

}  // namespace

TEST_CASE("planner matches state-space Bellman-Ford on 120 six-node graphs") {
  Lcg random(CROSSCHECK_SEED);
  int matches = 0;
  int infeasible = 0;
  int three_required = 0;

  for (int query = 0; query < 120; ++query) {
    const route::Graph graph = random_graph(6, random);
    const auto endpoints = distinct_endpoints(6, random);
    const int required_count = random.below(4);
    const vector<int> required =
        sample_required(6, endpoints.first, endpoints.second, required_count,
                        random);
    const long long expected = bellman_ford_oracle(
        graph, endpoints.first, endpoints.second, required);
    if (expected == ORACLE_INF) ++infeasible;
    if (required_count == 3) ++three_required;
    if (crosscheck_query(graph, endpoints.first, endpoints.second, required))
      ++matches;
  }

  CHECK_EQ(matches, 120);
  CHECK(infeasible > 0);
  CHECK(three_required > 0);
}

TEST_CASE("planner matches state-space Bellman-Ford on 200 dataset queries") {
  const route::Graph graph = route::load_edges_only("data/dataset.csv");
  const int vertex_count = static_cast<int>(graph.nodes.size());
  Lcg random(CROSSCHECK_SEED);
  int matches = 0;

  for (int query = 0; query < 200; ++query) {
    const auto endpoints = distinct_endpoints(vertex_count, random);
    const int required_count = random.below(6);
    const vector<int> required = sample_required(
        vertex_count, endpoints.first, endpoints.second, required_count,
        random);
    if (crosscheck_query(graph, endpoints.first, endpoints.second, required))
      ++matches;
  }

  CHECK_EQ(matches, 200);
}

TEST_CASE("planner matches state-space Bellman-Ford with up to five via points") {
  Lcg random(CROSSCHECK_SEED);
  int matches = 0;
  int five_required = 0;

  for (int query = 0; query < 50; ++query) {
    const route::Graph graph = random_graph(8, random);
    const auto endpoints = distinct_endpoints(8, random);
    const int required_count = query == 0 ? 5 : random.below(6);
    const vector<int> required =
        sample_required(8, endpoints.first, endpoints.second, required_count,
                        random);
    if (required_count == 5) ++five_required;
    if (crosscheck_query(graph, endpoints.first, endpoints.second, required))
      ++matches;
  }

  CHECK_EQ(matches, 50);
  CHECK(five_required > 0);
}
