#include "report.hpp"
#include "test_framework.hpp"

#include <optional>
#include <sstream>
#include <string>

TEST_CASE("report prints the Figure 1 itinerary") {
  const route::Graph graph =
      route::load_graph("data/fig1_nodes.csv", "data/fig1_edges.csv");
  const std::optional<route::Itinerary> itinerary =
      route::plan(graph, graph.idOf("A"), graph.idOf("D"),
                  {graph.idOf("B"), graph.idOf("C")});
  CHECK(itinerary.has_value());

  std::ostringstream output;
  route::print_itinerary(output, graph, *itinerary);
  CHECK(output.str().find("A → C → B → D") != std::string::npos);
  CHECK(output.str().find("43.000") != std::string::npos);
}

TEST_CASE("report marks the winning permutation") {
  const route::Graph graph =
      route::load_graph("data/fig1_nodes.csv", "data/fig1_edges.csv");
  route::PlanTrace trace;
  const std::optional<route::Itinerary> itinerary =
      route::plan(graph, graph.idOf("A"), graph.idOf("D"),
                  {graph.idOf("B"), graph.idOf("C")}, &trace);
  CHECK(itinerary.has_value());

  std::ostringstream output;
  route::print_permutations(output, graph, trace, itinerary->order);
  CHECK(output.str().find("56.000") != std::string::npos);
  CHECK(output.str().find("43.000") != std::string::npos);
  CHECK(output.str().find("* C → B") != std::string::npos);
}

TEST_CASE("display_width counts UTF-8 code points") {
  CHECK_EQ(route::display_width("∞ab"), static_cast<std::size_t>(3));
  CHECK_EQ(route::display_width("Đức"), static_cast<std::size_t>(3));
}
