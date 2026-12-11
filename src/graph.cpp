#include "graph.hpp"

#include <stdexcept>

namespace route {

int Graph::idOf(const std::string& code) const {
  const auto found = index.find(code);
  if (found == index.end()) {
    throw GraphError("unknown node id: " + code);
  }
  return found->second;
}

Graph load_graph(const std::string&, const std::string&) {
  throw std::logic_error("not implemented");
}

}  // namespace route
