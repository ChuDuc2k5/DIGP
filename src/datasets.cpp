#include "datasets.hpp"

#include "graph.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

namespace route {
namespace {

string trim_cr(string value) {
  if (!value.empty() && value.back() == '\r') value.pop_back();
  if (value.size() >= 3 && static_cast<unsigned char>(value[0]) == 0xef &&
      static_cast<unsigned char>(value[1]) == 0xbb &&
      static_cast<unsigned char>(value[2]) == 0xbf)
    value.erase(0, 3);
  return value;
}

bool supported_edge_header(const filesystem::path& file) {
  ifstream input(file);
  string header;
  if (!getline(input, header)) return false;
  header = trim_cr(header);
  return header == "source,target,weight" || header == "u,v,cost_vnd";
}

}  // namespace

vector<DataSource> discover_data_sources(const string& directory) {
  vector<DataSource> result;
  const filesystem::path root = filesystem::u8path(directory);
  error_code directory_error;
  if (!filesystem::is_directory(root, directory_error)) return result;

  error_code iteration_error;
  filesystem::directory_iterator iterator(root, iteration_error);
  const filesystem::directory_iterator end;
  for (; !iteration_error && iterator != end;
       iterator.increment(iteration_error)) {
    const filesystem::directory_entry& entry = *iterator;
    error_code file_error;
    if (!entry.is_regular_file(file_error) || file_error) continue;
    const filesystem::path file = entry.path();
    if (file.extension() != ".csv") continue;
    const string stem = file.stem().string();
    if (stem.size() > 6 && stem.substr(stem.size() - 6) == "_nodes") continue;

    DataSource source;
    if (stem.size() > 6 && stem.substr(stem.size() - 6) == "_edges") {
      source.name = stem.substr(0, stem.size() - 6);
      source.edges_file = file.string();
      const filesystem::path nodes = root / (source.name + "_nodes.csv");
      error_code nodes_error;
      if (filesystem::is_regular_file(nodes, nodes_error))
        source.nodes_file = nodes.string();
    } else {
      if (!supported_edge_header(file)) continue;
      source.name = stem;
      source.edges_file = file.string();
    }

    try {
      if (source.nodes_file.empty())
        (void)load_edges_only(source.edges_file);
      else
        (void)load_graph(source.nodes_file, source.edges_file);
      result.push_back(move(source));
    } catch (const GraphError&) {
      // Invalid fixtures and incomplete pairs are intentionally hidden.
    }
  }
  sort(result.begin(), result.end(), [](const DataSource& left,
                                        const DataSource& right) {
    return left.name < right.name;
  });
  return result;
}

}  // namespace route
