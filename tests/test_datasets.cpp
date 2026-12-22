#include "datasets.hpp"
#include "test_framework.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

TEST_CASE("data source discovery finds valid bundled graphs") {
  const vector<route::DataSource> sources = route::discover_data_sources("data");
  vector<string> names;
  for (const route::DataSource& source : sources) names.push_back(source.name);
  CHECK(find(names.begin(), names.end(), "dataset") != names.end());
  CHECK(find(names.begin(), names.end(), "fig1") != names.end());
  CHECK(find(names.begin(), names.end(), "graph7") != names.end());
  CHECK(find(names.begin(), names.end(), "invalid_negative") == names.end());
}

TEST_CASE("paired data source retains its nodes file") {
  const vector<route::DataSource> sources = route::discover_data_sources("data");
  const auto fig1 = find_if(sources.begin(), sources.end(),
                            [](const route::DataSource& source) {
                              return source.name == "fig1";
                            });
  CHECK(fig1 != sources.end());
  if (fig1 != sources.end()) CHECK(!fig1->nodes_file.empty());
}

TEST_CASE("missing nodes file does not stop data source discovery") {
  const string unique =
      "digp-datasets-" +
      to_string(chrono::high_resolution_clock::now().time_since_epoch().count());
  const filesystem::path directory = filesystem::temp_directory_path() / unique;
  filesystem::create_directory(directory);

  {
    ofstream edges(directory / "a_edges.csv");
    edges << "source,target,weight\n1,2,3\n";
  }
  {
    ofstream edges(directory / "z.csv");
    edges << "source,target,weight\n2,3,4\n";
  }

  const vector<route::DataSource> sources =
      route::discover_data_sources(directory.string());
  vector<string> names;
  for (const route::DataSource& source : sources) names.push_back(source.name);
  CHECK(find(names.begin(), names.end(), "a") != names.end());
  CHECK(find(names.begin(), names.end(), "z") != names.end());

  error_code cleanup_error;
  filesystem::remove_all(directory, cleanup_error);
}

TEST_CASE("missing data directory produces an empty list") {
  CHECK(route::discover_data_sources("data/does-not-exist").empty());
}
