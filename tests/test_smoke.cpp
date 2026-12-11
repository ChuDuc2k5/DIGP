#include "graph.hpp"
#include "test_framework.hpp"

TEST_CASE("Graph::idOf throws for an unknown id") {
  const route::Graph graph;
  CHECK_THROWS_AS(graph.idOf("unknown"), route::GraphError);
}
