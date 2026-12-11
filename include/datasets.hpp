#pragma once

#include <string>
#include <vector>

using namespace std;

namespace route {

struct DataSource {
  string name;
  string edges_file;
  string nodes_file;
};

vector<DataSource> discover_data_sources(const string& directory);

}  // namespace route
