#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include "graph.hpp"
#include "planner.hpp"
#include "report.hpp"

#include <algorithm>
#include <cctype>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct Arguments {
  std::string edges;
  std::string nodes;
  std::string from;
  std::string to;
  std::vector<std::string> via;
  bool trace = false;
};

struct ArgumentError : std::runtime_error {
  using std::runtime_error::runtime_error;
};

void print_usage(std::ostream& os) {
  os << "Cách dùng:\n"
        "  route --edges TỆP [--nodes TỆP] --from MÃ --to MÃ "
        "[--via A,B,C] [--trace]\n"
        "  route --help\n"
        "  route                 Mở chế độ tương tác\n";
}

std::string trim(std::string value) {
  const auto not_space = [](unsigned char character) {
    return !std::isspace(character);
  };
  value.erase(value.begin(),
              std::find_if(value.begin(), value.end(), not_space));
  value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(),
              value.end());
  return value;
}

std::vector<std::string> split_via(std::string text, bool allow_spaces) {
  std::vector<std::string> result;
  std::string current;
  for (const char character : text) {
    if (character == ',' ||
        (allow_spaces &&
         std::isspace(static_cast<unsigned char>(character)))) {
      current = trim(current);
      if (!current.empty()) result.push_back(current);
      current.clear();
    } else {
      current.push_back(character);
    }
  }
  current = trim(current);
  if (!current.empty()) result.push_back(current);
  return result;
}

Arguments parse_arguments(int argc, char* argv[]) {
  Arguments arguments;
  bool saw_edges = false;
  bool saw_nodes = false;
  bool saw_from = false;
  bool saw_to = false;
  bool saw_via = false;

  for (int i = 1; i < argc; ++i) {
    const std::string option = argv[i];
    auto value = [&]() -> std::string {
      if (i + 1 >= argc)
        throw ArgumentError("thiếu giá trị cho " + option);
      return argv[++i];
    };
    if (option == "--edges") {
      if (saw_edges) throw ArgumentError("--edges được chỉ định nhiều lần");
      saw_edges = true;
      arguments.edges = value();
    } else if (option == "--nodes") {
      if (saw_nodes) throw ArgumentError("--nodes được chỉ định nhiều lần");
      saw_nodes = true;
      arguments.nodes = value();
    } else if (option == "--from") {
      if (saw_from) throw ArgumentError("--from được chỉ định nhiều lần");
      saw_from = true;
      arguments.from = value();
    } else if (option == "--to") {
      if (saw_to) throw ArgumentError("--to được chỉ định nhiều lần");
      saw_to = true;
      arguments.to = value();
    } else if (option == "--via") {
      if (saw_via) throw ArgumentError("--via được chỉ định nhiều lần");
      saw_via = true;
      const std::string list = value();
      arguments.via = split_via(list, false);
      if (arguments.via.empty())
        throw ArgumentError("danh sách --via bị trống");
    } else if (option == "--trace") {
      if (arguments.trace)
        throw ArgumentError("--trace được chỉ định nhiều lần");
      arguments.trace = true;
    } else {
      throw ArgumentError("tùy chọn không hợp lệ: " + option);
    }
  }
  if (!saw_edges || !saw_from || !saw_to)
    throw ArgumentError("cần có --edges, --from và --to");
  if (arguments.edges.empty() || arguments.from.empty() || arguments.to.empty())
    throw ArgumentError("tên tệp và mã địa điểm không được trống");
  return arguments;
}

std::vector<int> resolve_via(const route::Graph& graph,
                             const std::vector<std::string>& codes) {
  std::vector<int> result;
  result.reserve(codes.size());
  for (const std::string& code : codes) result.push_back(graph.idOf(code));
  return result;
}

void print_trace(const route::Graph& graph, const route::PlanTrace& trace,
                 const std::vector<int>& best_order) {
  for (std::size_t i = 0; i < trace.runs.size(); ++i) {
    route::print_dijkstra_table(std::cout, graph, trace.runs[i],
                                trace.sources[i]);
    std::cout << '\n';
  }
  route::print_distance_matrix(std::cout, graph, trace);
  std::cout << '\n';
  route::print_permutations(std::cout, graph, trace, best_order);
  std::cout << '\n';
}

int run_route(const route::Graph& graph, const std::string& from,
              const std::string& to, const std::vector<std::string>& via_codes,
              bool show_trace) {
  const int source = graph.idOf(from);
  const int target = graph.idOf(to);
  route::PlanTrace trace;
  const std::optional<route::Itinerary> itinerary = route::plan(
      graph, source, target, resolve_via(graph, via_codes),
      show_trace ? &trace : nullptr);
  if (!itinerary) {
    std::cout << "Không có lộ trình\n";
    return 1;
  }
  if (show_trace) print_trace(graph, trace, itinerary->order);
  route::print_itinerary(std::cout, graph, *itinerary);
  return 0;
}

bool read_line(const std::string& prompt, std::string& value) {
  std::cout << prompt;
  return static_cast<bool>(std::getline(std::cin, value));
}

bool yes_answer(const std::string& value) {
  const std::string answer = trim(value);
  return answer == "c" || answer == "C" || answer == "co" ||
         answer == "Co" || answer == "CO" || answer == "có" ||
         answer == "Có" || answer == "y" || answer == "Y";
}

int interactive() {
  std::string edges_file = "data/dataset.csv";
  std::optional<route::Graph> graph;

  while (true) {
    std::cout << "\n=== TÌM LỘ TRÌNH ===\n"
                 "Tệp hiện tại: "
              << edges_file
              << "\n1. Chọn tệp dữ liệu\n"
                 "2. Xem danh sách địa điểm\n"
                 "3. Tìm lộ trình\n"
                 "0. Thoát\n";
    std::string choice;
    if (!read_line("Lựa chọn: ", choice)) return 0;
    choice = trim(choice);
    if (choice == "0") return 0;

    if (choice == "1") {
      std::string selected;
      if (!read_line("Tệp cạnh [data/dataset.csv]: ", selected)) return 0;
      selected = trim(selected);
      edges_file = selected.empty() ? "data/dataset.csv" : selected;
      try {
        graph = route::load_edges_only(edges_file);
        std::cout << "Đã nạp dữ liệu.\n";
      } catch (const route::GraphError& error) {
        graph.reset();
        std::cerr << "Lỗi: " << error.what() << '\n';
      }
      continue;
    }

    if (choice != "2" && choice != "3") {
      std::cout << "Lựa chọn không hợp lệ.\n";
      continue;
    }

    if (!graph) {
      try {
        graph = route::load_edges_only(edges_file);
      } catch (const route::GraphError& error) {
        std::cerr << "Lỗi: " << error.what() << '\n';
        continue;
      }
    }
    if (choice == "2") {
      route::print_graph_summary(std::cout, *graph);
      continue;
    }

    std::string from;
    std::string to;
    std::string via;
    std::string trace;
    if (!read_line("Mã điểm đầu: ", from) ||
        !read_line("Mã điểm cuối: ", to) ||
        !read_line("Điểm ghé (cách nhau bởi dấu cách hoặc dấu phẩy): ", via) ||
        !read_line("Hiện các bảng từng bước? [c/K]: ", trace))
      return 0;
    try {
      (void)run_route(*graph, trim(from), trim(to), split_via(via, true),
                      yes_answer(trace));
    } catch (const route::GraphError& error) {
      std::cerr << "Lỗi: " << error.what() << '\n';
    } catch (const route::PlanError& error) {
      std::cerr << "Lỗi: " << error.what() << '\n';
    }
  }
}

}  // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
  SetConsoleOutputCP(CP_UTF8);
  SetConsoleCP(CP_UTF8);
#endif

  if (argc == 1) return interactive();
  if (argc == 2 && std::string(argv[1]) == "--help") {
    print_usage(std::cout);
    return 0;
  }

  try {
    const Arguments arguments = parse_arguments(argc, argv);
    const route::Graph graph =
        arguments.nodes.empty()
            ? route::load_edges_only(arguments.edges)
            : route::load_graph(arguments.nodes, arguments.edges);
    return run_route(graph, arguments.from, arguments.to, arguments.via,
                     arguments.trace);
  } catch (const ArgumentError& error) {
    std::cerr << "Lỗi: " << error.what() << '\n';
  } catch (const route::GraphError& error) {
    std::cerr << "Lỗi: " << error.what() << '\n';
  } catch (const route::PlanError& error) {
    std::cerr << "Lỗi: " << error.what() << '\n';
  }
  return 2;
}
