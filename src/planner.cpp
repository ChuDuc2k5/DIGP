#include "planner.hpp"

#include <stdexcept>

namespace route {

std::optional<Itinerary> plan(const Graph&, int, int, std::vector<int>,
                              PlanTrace*) {
  throw std::logic_error("not implemented");
}

}  // namespace route
