#include "graph.hpp"
#include "planner.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

namespace {

constexpr int WARMUP_CALLS = 20;
constexpr int BATCH_COUNT = 11;
constexpr int CALLS_PER_BATCH = 100;

volatile long long benchmark_sink = 0;

struct BenchmarkCase {
  string name;
  route::Graph graph;
  string start;
  string finish;
  vector<string> via;
};

struct BenchmarkResult {
  string graph;
  int k;
  long long permutations;
  long long lookups;
  int dijkstra_runs;
  long long cost;
  string route;
  double median_us;
};

long long factorial(int value) {
  long long result = 1;
  for (int i = 2; i <= value; ++i) result *= i;
  return result;
}

string join_route(const route::Graph& graph, const vector<int>& path) {
  string result;
  for (size_t i = 0; i < path.size(); ++i) {
    if (i != 0) result += " → ";
    result += graph.nodes[static_cast<size_t>(path[i])].id;
  }
  return result;
}

string csv_field(const string& value) {
  if (value.find_first_of(",\"\r\n") == string::npos) return value;
  string escaped = "\"";
  for (const char character : value) {
    if (character == '\"') escaped += '\"';
    escaped += character;
  }
  escaped += '\"';
  return escaped;
}

BenchmarkResult run_case(const BenchmarkCase& benchmark, int k) {
  const int start = benchmark.graph.idOf(benchmark.start);
  const int finish = benchmark.graph.idOf(benchmark.finish);
  vector<int> via;
  via.reserve(static_cast<size_t>(k));
  for (int i = 0; i < k; ++i)
    via.push_back(benchmark.graph.idOf(benchmark.via[static_cast<size_t>(i)]));

  optional<route::Itinerary> answer;
  for (int i = 0; i < WARMUP_CALLS; ++i) {
    answer = route::plan(benchmark.graph, start, finish, via);
    if (!answer) throw runtime_error("no route for benchmark case");
    benchmark_sink += answer->cost;
  }

  vector<double> batch_means;
  batch_means.reserve(BATCH_COUNT);
  for (int batch = 0; batch < BATCH_COUNT; ++batch) {
    const auto begin = chrono::steady_clock::now();
    for (int call = 0; call < CALLS_PER_BATCH; ++call) {
      answer = route::plan(benchmark.graph, start, finish, via);
      if (!answer) throw runtime_error("no route for benchmark case");
      benchmark_sink += answer->cost;
    }
    const auto end = chrono::steady_clock::now();
    const double elapsed_us =
        chrono::duration<double, micro>(end - begin).count();
    batch_means.push_back(elapsed_us / CALLS_PER_BATCH);
  }

  sort(batch_means.begin(), batch_means.end());
  const long long permutations = factorial(k);
  return {benchmark.name,
          k,
          permutations,
          static_cast<long long>(k + 1) * permutations,
          k + 1,
          answer->cost,
          join_route(benchmark.graph, answer->path),
          batch_means[BATCH_COUNT / 2]};
}

void print_markdown(const vector<BenchmarkResult>& results) {
  cout << "| graph | k | k! | lookups | Dijkstra runs | optimal cost (VND) | route | median (us) |\n";
  cout << "|---|---:|---:|---:|---:|---:|---|---:|\n";
  for (const BenchmarkResult& result : results) {
    cout << "| " << result.graph << " | " << result.k << " | "
         << result.permutations << " | " << result.lookups << " | "
         << result.dijkstra_runs << " | " << result.cost << " | "
         << result.route << " | " << fixed << setprecision(2)
         << result.median_us << " |\n";
  }
}

void write_csv(const string& filename,
               const vector<BenchmarkResult>& results) {
  ofstream output(filename, ios::binary);
  if (!output) throw runtime_error("cannot open CSV output: " + filename);
  output << "graph,k,perms,lookups,dijkstra_runs,cost_vnd,route,median_us\n";
  for (const BenchmarkResult& result : results) {
    output << csv_field(result.graph) << ',' << result.k << ','
           << result.permutations << ',' << result.lookups << ','
           << result.dijkstra_runs << ',' << result.cost << ','
           << csv_field(result.route) << ',' << fixed << setprecision(2)
           << result.median_us << '\n';
  }
  if (!output) throw runtime_error("cannot write CSV output: " + filename);
}

string parse_csv_path(int argc, char* argv[]) {
  if (argc != 3 || string(argv[1]) != "--csv" || string(argv[2]).empty())
    throw invalid_argument("usage: bench --csv FILE");
  return argv[2];
}

}  // namespace

int main(int argc, char* argv[]) {
  try {
    const string csv_path = parse_csv_path(argc, argv);
    vector<BenchmarkCase> cases;
    cases.push_back({"graph7", route::load_graph("data/graph7_nodes.csv",
                                                 "data/graph7_edges.csv"),
                     "A", "G", {"B", "C", "D", "E", "F"}});
    cases.push_back({"dataset", route::load_edges_only("data/dataset.csv"),
                     "DA", "BHH", {"SG", "NB", "LT", "CCL", "BQ"}});

    vector<BenchmarkResult> results;
    results.reserve(cases.size() * 6);
    for (const BenchmarkCase& benchmark : cases) {
      for (int k = 0; k <= 5; ++k)
        results.push_back(run_case(benchmark, k));
    }

    cout << "Compiler: " << __VERSION__ << '\n';
#ifdef DIGP_BENCH_FLAGS
    cout << "Flags: " << DIGP_BENCH_FLAGS << '\n';
#else
    cout << "Flags: -std=c++17 -O2 -Wall -Wextra -pedantic -Iinclude -Itests"
         << '\n';
#endif
    cout << '\n';
    print_markdown(results);
    write_csv(csv_path, results);
    return 0;
  } catch (const exception& error) {
    cerr << "bench: " << error.what() << '\n';
    return 2;
  }
}
