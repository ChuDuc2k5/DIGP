#include "datasets.hpp"
#include "test_framework.hpp"

#include <algorithm>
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
  CHECK(!fig1->nodes_file.empty());
}

TEST_CASE("missing data directory produces an empty list") {
  CHECK(route::discover_data_sources("data/does-not-exist").empty());
}
