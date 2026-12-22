#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

#include "graph.hpp"
#include "planner.hpp"
#include "report.hpp"
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
#include "gui_app.hpp"
#include "graphics.h"
#include "visual.hpp"
#endif

#include <algorithm>
#include <cctype>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

namespace {

struct Arguments {
  string edges;
  string nodes;
  string from;
  string to;
  vector<string> via;
  bool trace = false;
  string snapshot;
  string snapshot_view = "route";
  bool gui = false;
  string gui_snapshot;
  string gui_mode = "route";
};

struct ArgumentError : runtime_error {
  using runtime_error::runtime_error;
};

void print_usage(ostream& os) {
  os << "Cách dùng:\n"
        "  route --edges TỆP [--nodes TỆP] --from MÃ --to MÃ "
        "[--via A,B,C] [--trace]"
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
        " [--snapshot TỆP.bmp] [--snapshot-view route|dijkstra|perm|matrix]"
        "\n  route --gui [--edges TỆP] [--nodes TỆP]"
        "\n  route --gui-snapshot TỆP.bmp --gui-mode data|places|route|demo "
        "[--edges TỆP] [--nodes TỆP] [--from MÃ --to MÃ --via A,B]"
#endif
        "\n"
        "  route --help\n"
        "  route                 Mở chế độ tương tác\n";
}

string trim(string value) {
  const auto not_space = [](unsigned char character) {
    return !isspace(character);
  };
  value.erase(value.begin(),
              find_if(value.begin(), value.end(), not_space));
  value.erase(find_if(value.rbegin(), value.rend(), not_space).base(),
              value.end());
  return value;
}

vector<string> split_via(string text, bool allow_spaces) {
  vector<string> result;
  string current;
  for (const char character : text) {
    if (character == ',' ||
        (allow_spaces &&
         isspace(static_cast<unsigned char>(character)))) {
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
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
  bool saw_snapshot_view = false;
  bool saw_gui_mode = false;
  bool saw_gui = false;
#endif

  for (int i = 1; i < argc; ++i) {
    const string option = argv[i];
    auto value = [&]() -> string {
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
      const string list = value();
      arguments.via = split_via(list, false);
      if (arguments.via.empty())
        throw ArgumentError("danh sách --via bị trống");
    } else if (option == "--trace") {
      if (arguments.trace)
        throw ArgumentError("--trace được chỉ định nhiều lần");
      arguments.trace = true;
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
    } else if (option == "--gui") {
      if (saw_gui) throw ArgumentError("--gui được chỉ định nhiều lần");
      saw_gui = true;
      arguments.gui = true;
    } else if (option == "--gui-snapshot") {
      if (!arguments.gui_snapshot.empty())
        throw ArgumentError("--gui-snapshot được chỉ định nhiều lần");
      arguments.gui_snapshot = value();
      if (arguments.gui_snapshot.empty())
        throw ArgumentError("tên tệp --gui-snapshot không được trống");
      arguments.gui = true;
    } else if (option == "--gui-mode") {
      if (saw_gui_mode) throw ArgumentError("--gui-mode được chỉ định nhiều lần");
      saw_gui_mode = true;
      arguments.gui_mode = value();
      if (arguments.gui_mode != "data" && arguments.gui_mode != "places" &&
          arguments.gui_mode != "route" && arguments.gui_mode != "demo")
        throw ArgumentError("--gui-mode phải là data, places, route hoặc demo");
    } else if (option == "--snapshot") {
      if (!arguments.snapshot.empty())
        throw ArgumentError("--snapshot được chỉ định nhiều lần");
      arguments.snapshot = value();
      if (arguments.snapshot.empty())
        throw ArgumentError("tên tệp --snapshot không được trống");
    } else if (option == "--snapshot-view") {
      if (saw_snapshot_view)
        throw ArgumentError("--snapshot-view được chỉ định nhiều lần");
      saw_snapshot_view = true;
      arguments.snapshot_view = value();
      if (arguments.snapshot_view != "route" &&
          arguments.snapshot_view != "dijkstra" &&
          arguments.snapshot_view != "perm" &&
          arguments.snapshot_view != "matrix")
        throw ArgumentError("--snapshot-view phải là route, dijkstra, perm hoặc matrix");
#endif
    } else {
      throw ArgumentError("tùy chọn không hợp lệ: " + option);
    }
  }
  if (arguments.gui) {
    if (!saw_edges) arguments.edges = "data/dataset.csv";
    if (arguments.edges.empty()) throw ArgumentError("tên tệp không được trống");
    if (saw_nodes && !saw_edges)
      throw ArgumentError("--nodes cần đi cùng --edges trong chế độ GUI");
    if (saw_from != saw_to)
      throw ArgumentError("--from và --to phải được dùng cùng nhau");
    if (saw_via && !saw_from)
      throw ArgumentError("--via cần đi cùng --from và --to");
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
    if (saw_gui_mode && arguments.gui_snapshot.empty())
      throw ArgumentError("--gui-mode cần đi cùng --gui-snapshot");
#endif
    return arguments;
  }
  if (!saw_edges || !saw_from || !saw_to)
    throw ArgumentError("cần có --edges, --from và --to");
  if (arguments.edges.empty() || arguments.from.empty() || arguments.to.empty())
    throw ArgumentError("tên tệp và mã địa điểm không được trống");
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
  if (saw_snapshot_view && arguments.snapshot.empty())
    throw ArgumentError("--snapshot-view cần đi cùng --snapshot");
#endif
  return arguments;
}

vector<int> resolve_via(const route::Graph& graph,
                             const vector<string>& codes) {
  vector<int> result;
  result.reserve(codes.size());
  for (const string& code : codes) result.push_back(graph.idOf(code));
  return result;
}

void print_trace(const route::Graph& graph, const route::PlanTrace& trace,
                 const vector<int>& best_order) {
  for (size_t i = 0; i < trace.runs.size(); ++i) {
    route::print_dijkstra_table(cout, graph, trace.runs[i],
                                trace.sources[i]);
    cout << '\n';
  }
  route::print_distance_matrix(cout, graph, trace);
  cout << '\n';
  route::print_permutations(cout, graph, trace, best_order);
  cout << '\n';
}

int run_route(const route::Graph& graph, const string& from,
              const string& to, const vector<string>& via_codes,
              bool show_trace, const string& snapshot = "",
              const string& snapshot_view = "route",
              route::Itinerary* saved_itinerary = nullptr,
              route::PlanTrace* saved_trace = nullptr) {
  const int source = graph.idOf(from);
  const int target = graph.idOf(to);
  route::PlanTrace trace;
  const optional<route::Itinerary> itinerary = route::plan(
      graph, source, target, resolve_via(graph, via_codes),
      (show_trace || !snapshot.empty() || saved_trace != nullptr) ? &trace : nullptr);
  if (!itinerary) {
    cout << "Không có lộ trình\n";
    return 1;
  }
  if (show_trace) print_trace(graph, trace, itinerary->order);
  route::print_itinerary(cout, graph, *itinerary);
  if (saved_itinerary != nullptr) *saved_itinerary = *itinerary;
  if (saved_trace != nullptr) *saved_trace = trace;
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
  if (!snapshot.empty()) {
    route::open_graphics();
    route::SnapshotView view = route::SnapshotView::route;
    if (snapshot_view == "dijkstra") view = route::SnapshotView::dijkstra;
    else if (snapshot_view == "perm") view = route::SnapshotView::perm;
    else if (snapshot_view == "matrix") view = route::SnapshotView::matrix;
    route::draw_snapshot(graph, *itinerary, trace, view);
    try {
      route::save_graphics(snapshot);
    } catch (...) {
      route::close_graphics();
      throw;
    }
    route::close_graphics();
  }
#else
  (void)snapshot;
  (void)snapshot_view;
#endif
  return 0;
}

bool read_line(const string& prompt, string& value) {
  cout << prompt;
  return static_cast<bool>(getline(cin, value));
}

bool yes_answer(const string& value) {
  const string answer = trim(value);
  return answer == "c" || answer == "C" || answer == "co" ||
         answer == "Co" || answer == "CO" || answer == "có" ||
         answer == "Có" || answer == "y" || answer == "Y";
}

int interactive() {
  string edges_file = "data/dataset.csv";
  string nodes_file;
  optional<route::Graph> graph;
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
  optional<route::Itinerary> last_itinerary;
  route::PlanTrace last_trace;
#endif

  while (true) {
    cout << "\n=== TÌM LỘ TRÌNH ===\n"
                 "Tệp hiện tại: "
              << edges_file
              << "\n1. Chọn tệp dữ liệu\n"
                 "2. Xem danh sách địa điểm\n"
                 "3. Tìm lộ trình\n"
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
                 "4. Mở giao diện đồ họa (chọn mọi chức năng bằng chuột)\n"
                 "5. Minh họa thuật toán cho lộ trình vừa tìm\n"
#endif
                 "0. Thoát\n";
    string choice;
    if (!read_line("Lựa chọn: ", choice)) return 0;
    choice = trim(choice);
    if (choice == "0") return 0;

    if (choice == "1") {
      string selected;
      if (!read_line("Tệp cạnh [data/dataset.csv]: ", selected)) return 0;
      selected = trim(selected);
      edges_file = selected.empty() ? "data/dataset.csv" : selected;
      nodes_file.clear();
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
      last_itinerary.reset();
      last_trace = {};
#endif
      try {
        graph = route::load_edges_only(edges_file);
        cout << "Đã nạp dữ liệu.\n";
      } catch (const route::GraphError& error) {
        graph.reset();
        cerr << "Lỗi: " << error.what() << '\n';
      }
      continue;
    }

    if (choice != "2" && choice != "3"
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
        && choice != "4" && choice != "5"
#endif
    ) {
      cout << "Lựa chọn không hợp lệ.\n";
      continue;
    }

    if (!graph) {
      try {
        graph = route::load_edges_only(edges_file);
      } catch (const route::GraphError& error) {
        cerr << "Lỗi: " << error.what() << '\n';
        continue;
      }
    }
    if (choice == "2") {
      route::print_graph_summary(cout, *graph);
      continue;
    }
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
    if (choice == "4") {
      route::run_gui(*graph, edges_file, nodes_file);
      last_itinerary.reset();
      last_trace = {};
      continue;
    }
    if (choice == "5") {
      if (!last_itinerary) {
        cout << "Hãy tìm một lộ trình trước (mục 3).\n";
        continue;
      }
      route::open_graphics();
      bool show_steps = true;
      for (size_t i = 0; i < last_trace.runs.size() && show_steps; ++i)
        show_steps = route::animate_dijkstra(
            *graph, last_trace.runs[i], last_trace.sources[i]);
      if (show_steps)
        show_steps = route::show_distance_matrix(*graph, last_trace);
      if (show_steps)
        show_steps = route::show_permutations(
            *graph, last_trace, last_itinerary->order);
      if (show_steps)
        show_steps = route::animate_route(*graph, *last_itinerary);
      route::close_graphics();
      continue;
    }
#endif

    string from;
    string to;
    string via;
    string trace;
    if (!read_line("Mã điểm đầu: ", from) ||
        !read_line("Mã điểm cuối: ", to) ||
        !read_line("Điểm ghé (cách nhau bởi dấu cách hoặc dấu phẩy): ", via) ||
        !read_line("Hiện các bảng từng bước? (c/k): ", trace))
      return 0;
    try {
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
      route::Itinerary found;
      route::PlanTrace found_trace;
      if (run_route(*graph, trim(from), trim(to), split_via(via, true),
                    yes_answer(trace), "", "route", &found, &found_trace) == 0) {
        last_itinerary = move(found);
        last_trace = move(found_trace);
      }
#else
      (void)run_route(*graph, trim(from), trim(to), split_via(via, true),
                      yes_answer(trace));
#endif
    } catch (const route::GraphError& error) {
      cerr << "Lỗi: " << error.what() << '\n';
    } catch (const route::PlanError& error) {
      cerr << "Lỗi: " << error.what() << '\n';
    }
  }
}

}  // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
  SetConsoleOutputCP(CP_UTF8);
  SetConsoleCP(CP_UTF8);
#endif

  try {
    if (argc == 1) return interactive();
    for (int i = 1; i < argc; ++i)
      if (string(argv[i]) == "--help") {
        print_usage(cout);
        return 0;
      }
    const Arguments arguments = parse_arguments(argc, argv);
    route::Graph graph =
        arguments.nodes.empty()
            ? route::load_edges_only(arguments.edges)
            : route::load_graph(arguments.nodes, arguments.edges);
#if defined(_WIN32) && defined(DIGP_GRAPHICS)
    if (arguments.gui) {
      route::GuiLaunch launch;
      if (arguments.gui_mode == "data") launch.mode = route::GuiMode::data;
      else if (arguments.gui_mode == "places") launch.mode = route::GuiMode::places;
      else if (arguments.gui_mode == "demo") launch.mode = route::GuiMode::demo;
      launch.snapshot_file = arguments.gui_snapshot;
      launch.from = arguments.from;
      launch.to = arguments.to;
      launch.via = arguments.via;
      string edges = arguments.edges;
      string nodes = arguments.nodes;
      route::run_gui(graph, edges, nodes, launch);
      return 0;
    }
#endif
    return run_route(graph, arguments.from, arguments.to, arguments.via,
                     arguments.trace, arguments.snapshot,
                     arguments.snapshot_view);
  } catch (const ArgumentError& error) {
    cerr << "Lỗi: " << error.what() << '\n';
  } catch (const route::GraphError& error) {
    cerr << "Lỗi: " << error.what() << '\n';
  } catch (const route::PlanError& error) {
    cerr << "Lỗi: " << error.what() << '\n';
  } catch (const exception& error) {
    cerr << "Lỗi: " << error.what() << '\n';
  }
  return 2;
}
