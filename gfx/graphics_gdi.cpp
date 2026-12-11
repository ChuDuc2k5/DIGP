#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// Không include <conio.h>: tệp này khai báo getch()/kbhit() kiểu C, xung đột với
// getch()/kbhit() của graphics.h. Chỉ khai báo hai hàm cần dùng của CRT.
extern "C" int _getch(void);
extern "C" int _kbhit(void);

#include "graphics.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace std;

namespace {

struct Surface {
  HDC dc = nullptr;
  HBITMAP bitmap = nullptr;
  HGDIOBJ old_bitmap = nullptr;
  uint32_t* pixels = nullptr;
};

struct State {
  int width = 0;
  int height = 0;
  int color = WHITE;
  int background = BLACK;
  int fill_color = WHITE;
  int line_style = SOLID_LINE;
  int thickness = 1;
  int text_size = 1;
  int text_direction = 0;
  int horizontal = LEFT_TEXT;
  int vertical = TOP_TEXT;
  int active_page = 0;
  int visual_page = 0;
  bool double_buffered = false;
  bool allow_close = true;
  bool hidden = false;
  bool shown = false;
  bool ready = false;
  bool closed = true;
  bool last_write_ok = false;
  HWND window = nullptr;
  vector<Surface> surfaces;
  deque<POINT> left_clicks;
  POINT mouse_position{-1, -1};
  deque<int> keys;
  mutex lock;
  condition_variable condition;
  thread window_thread;
};

State state;

COLORREF palette_color(int color) {
  static const COLORREF palette[16] = {
      RGB(0, 0, 0),       RGB(0, 0, 170),     RGB(0, 170, 0),
      RGB(0, 170, 170),   RGB(170, 0, 0),     RGB(170, 0, 170),
      RGB(170, 85, 0),    RGB(170, 170, 170), RGB(85, 85, 85),
      RGB(85, 85, 255),   RGB(85, 255, 85),   RGB(85, 255, 255),
      RGB(255, 85, 85),   RGB(255, 85, 255),  RGB(255, 255, 85),
      RGB(255, 255, 255)};
  if ((color & 0x04000000) != 0)
    return RGB(color & 0xff, (color >> 8) & 0xff, (color >> 16) & 0xff);
  return palette[max(0, min(15, color))];
}

wstring utf8(const char* text) {
  if (text == nullptr || *text == '\0') return L"";
  const int count = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
  if (count <= 1) return L"";
  vector<wchar_t> buffer(static_cast<size_t>(count));
  MultiByteToWideChar(CP_UTF8, 0, text, -1, buffer.data(), count);
  return wstring(buffer.data());
}

HFONT make_font() {
  const int height = max(12, state.text_size * 15);
  return CreateFontW(height, 0, state.text_direction == 0 ? 0 : 900,
                     state.text_direction == 0 ? 0 : 900, FW_NORMAL, FALSE,
                     FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                     CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                     DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
}

Surface& active_surface() {
  return state.surfaces[static_cast<size_t>(state.active_page)];
}

void request_paint() {
  if (!state.double_buffered && state.active_page == state.visual_page &&
      state.window != nullptr)
    InvalidateRect(state.window, nullptr, FALSE);
}

HPEN select_pen(HDC dc) {
  int style = PS_SOLID;
  if (state.line_style != SOLID_LINE) style = PS_DASH;
  HPEN pen = CreatePen(style, max(1, state.thickness),
                       palette_color(state.color));
  SelectObject(dc, pen);
  return pen;
}

void create_surfaces() {
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = state.width;
  info.bmiHeader.biHeight = -state.height;
  info.bmiHeader.biPlanes = 1;
  info.bmiHeader.biBitCount = 32;
  info.bmiHeader.biCompression = BI_RGB;
  HDC screen = GetDC(nullptr);
  state.surfaces.resize(2);
  for (Surface& surface : state.surfaces) {
    surface.dc = CreateCompatibleDC(screen);
    void* pixels = nullptr;
    surface.bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &pixels,
                                      nullptr, 0);
    surface.pixels = static_cast<uint32_t*>(pixels);
    surface.old_bitmap = SelectObject(surface.dc, surface.bitmap);
    RECT bounds{0, 0, state.width, state.height};
    HBRUSH brush = CreateSolidBrush(palette_color(state.background));
    FillRect(surface.dc, &bounds, brush);
    DeleteObject(brush);
  }
  ReleaseDC(nullptr, screen);
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam,
                             LPARAM lparam) {
  if (message == WM_ERASEBKGND) return 1;
  if (message == WM_PAINT) {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(window, &paint);
    lock_guard<mutex> guard(state.lock);
    if (!state.surfaces.empty()) {
      BitBlt(dc, 0, 0, state.width, state.height,
             state.surfaces[static_cast<size_t>(state.visual_page)].dc, 0, 0,
             SRCCOPY);
    }
    EndPaint(window, &paint);
    return 0;
  }
  if (message == WM_LBUTTONDOWN) {
    lock_guard<mutex> guard(state.lock);
    state.left_clicks.push_back(
        {static_cast<LONG>(static_cast<short>(LOWORD(lparam))),
         static_cast<LONG>(static_cast<short>(HIWORD(lparam)))});
    return 0;
  }
  if (message == WM_MOUSEMOVE) {
    lock_guard<mutex> guard(state.lock);
    state.mouse_position =
        {static_cast<LONG>(static_cast<short>(LOWORD(lparam))),
         static_cast<LONG>(static_cast<short>(HIWORD(lparam)))};
    return 0;
  }
  if (message == WM_CHAR) {
    lock_guard<mutex> guard(state.lock);
    state.keys.push_back(static_cast<int>(wparam));
    return 0;
  }
  if (message == WM_CLOSE) {
    bool allow_close = true;
    {
      lock_guard<mutex> guard(state.lock);
      allow_close = state.allow_close;
    }
    if (!allow_close && wparam != 1) return 0;
    // Nhả khóa trước khi DestroyWindow: hàm này gửi WM_DESTROY đồng bộ,
    // và handler WM_DESTROY cũng khóa state.lock (khóa lồng sẽ bị treo).
    DestroyWindow(window);
    return 0;
  }
  if (message == WM_DESTROY) {
    {
      lock_guard<mutex> guard(state.lock);
      state.closed = true;
      state.window = nullptr;
    }
    state.condition.notify_all();
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(window, message, wparam, lparam);
}

void window_main(string title, int left, int top, bool hidden) {
  const HINSTANCE instance = GetModuleHandleW(nullptr);
  const wchar_t* class_name = L"DIGP_Graphics_Window";
  WNDCLASSW window_class{};
  window_class.lpfnWndProc = window_proc;
  window_class.hInstance = instance;
  window_class.hCursor = LoadCursor(nullptr, IDC_ARROW);
  window_class.lpszClassName = class_name;
  RegisterClassW(&window_class);

  RECT rect{0, 0, state.width, state.height};
  AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
  const wstring wide_title = utf8(title.c_str());
  HWND window = CreateWindowW(class_name, wide_title.c_str(),
                              WS_OVERLAPPEDWINDOW, left, top,
                              rect.right - rect.left, rect.bottom - rect.top,
                              nullptr, nullptr, instance, nullptr);
  {
    lock_guard<mutex> guard(state.lock);
    state.window = window;
    create_surfaces();
    state.shown = !hidden && !state.double_buffered;
    state.ready = true;
    state.closed = window == nullptr;
  }
  state.condition.notify_all();
  if (window == nullptr) return;
  if (!hidden && !state.double_buffered) {
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
  }
  MSG message{};
  while (GetMessageW(&message, nullptr, 0, 0) > 0) {
    TranslateMessage(&message);
    DispatchMessageW(&message);
  }
}

template <typename Draw>
void draw_locked(Draw draw) {
  lock_guard<mutex> guard(state.lock);
  if (state.surfaces.empty()) return;
  draw(active_surface().dc);
  request_paint();
}

SIZE measure(const char* text) {
  SIZE size{};
  if (state.surfaces.empty()) return size;
  const wstring value = utf8(text);
  HFONT font = make_font();
  HGDIOBJ old = SelectObject(active_surface().dc, font);
  GetTextExtentPoint32W(active_surface().dc, value.c_str(),
                        static_cast<int>(value.size()), &size);
  SelectObject(active_surface().dc, old);
  DeleteObject(font);
  return size;
}

}  // namespace

void initwindow(int w, int h, const char* title, int left, int top, bool dbflag,
                bool closeflag) {
  closegraph();
  {
    lock_guard<mutex> guard(state.lock);
    state.width = max(1, w);
    state.height = max(1, h);
    state.double_buffered = dbflag;
    state.allow_close = closeflag;
    state.hidden = false;
    state.shown = false;
    state.ready = false;
    state.closed = false;
    state.active_page = dbflag ? 1 : 0;
    state.visual_page = 0;
    state.left_clicks.clear();
    state.mouse_position = {-1, -1};
    state.keys.clear();
  }
  const char* hidden_value = getenv("DIGP_GFX_HIDDEN");
  const bool hidden = hidden_value != nullptr && string(hidden_value) == "1";
  {
    lock_guard<mutex> guard(state.lock);
    state.hidden = hidden;
  }
  state.window_thread = thread(window_main, title == nullptr ? "Windows BGI" : title,
                               left, top, hidden);
  unique_lock<mutex> guard(state.lock);
  state.condition.wait(guard, [] { return state.ready; });
}

void closegraph() {
  HWND window = nullptr;
  {
    lock_guard<mutex> guard(state.lock);
    window = state.window;
  }
  if (window != nullptr) PostMessageW(window, WM_CLOSE, 1, 0);
  if (state.window_thread.joinable()) state.window_thread.join();
  lock_guard<mutex> guard(state.lock);
  for (Surface& surface : state.surfaces) {
    if (surface.dc != nullptr && surface.old_bitmap != nullptr)
      SelectObject(surface.dc, surface.old_bitmap);
    if (surface.bitmap != nullptr) DeleteObject(surface.bitmap);
    if (surface.dc != nullptr) DeleteDC(surface.dc);
  }
  state.surfaces.clear();
  state.closed = true;
  state.ready = false;
}

void cleardevice() {
  draw_locked([](HDC dc) {
    RECT bounds{0, 0, state.width, state.height};
    HBRUSH brush = CreateSolidBrush(palette_color(state.background));
    FillRect(dc, &bounds, brush);
    DeleteObject(brush);
  });
}

int getmaxx() { return max(0, state.width - 1); }
int getmaxy() { return max(0, state.height - 1); }
void setcolor(int color) { state.color = color; }
int getcolor() { return state.color; }
void setbkcolor(int color) { state.background = color; }
void setfillstyle(int, int color) { state.fill_color = color; }
void setlinestyle(int style, unsigned, int thickness) {
  state.line_style = style;
  state.thickness = max(1, thickness);
}

void line(int x1, int y1, int x2, int y2) {
  draw_locked([=](HDC dc) {
    select_pen(dc);
    MoveToEx(dc, x1, y1, nullptr);
    LineTo(dc, x2, y2);
    DeleteObject(SelectObject(dc, GetStockObject(BLACK_PEN)));
  });
}

void rectangle(int left, int top, int right, int bottom) {
  draw_locked([=](HDC dc) {
    select_pen(dc);
    HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Rectangle(dc, left, top, right, bottom);
    SelectObject(dc, old_brush);
    DeleteObject(SelectObject(dc, GetStockObject(BLACK_PEN)));
  });
}

void bar(int left, int top, int right, int bottom) {
  draw_locked([=](HDC dc) {
    RECT bounds{left, top, right, bottom};
    HBRUSH brush = CreateSolidBrush(palette_color(state.fill_color));
    FillRect(dc, &bounds, brush);
    DeleteObject(brush);
  });
}

void circle(int x, int y, int radius) {
  draw_locked([=](HDC dc) {
    select_pen(dc);
    HGDIOBJ old_brush = SelectObject(dc, GetStockObject(NULL_BRUSH));
    Ellipse(dc, x - radius, y - radius, x + radius + 1, y + radius + 1);
    SelectObject(dc, old_brush);
    DeleteObject(SelectObject(dc, GetStockObject(BLACK_PEN)));
  });
}

void fillellipse(int x, int y, int xradius, int yradius) {
  draw_locked([=](HDC dc) {
    select_pen(dc);
    HBRUSH brush = CreateSolidBrush(palette_color(state.fill_color));
    HGDIOBJ old_brush = SelectObject(dc, brush);
    Ellipse(dc, x - xradius, y - yradius, x + xradius + 1, y + yradius + 1);
    SelectObject(dc, old_brush);
    DeleteObject(brush);
    DeleteObject(SelectObject(dc, GetStockObject(BLACK_PEN)));
  });
}

void outtextxy(int x, int y, char* text) {
  draw_locked([=](HDC dc) {
    const wstring value = utf8(text);
    HFONT font = make_font();
    HGDIOBJ old_font = SelectObject(dc, font);
    SetTextColor(dc, palette_color(state.color));
    SetBkMode(dc, TRANSPARENT);
    SIZE size{};
    GetTextExtentPoint32W(dc, value.c_str(), static_cast<int>(value.size()),
                          &size);
    int draw_x = x;
    int draw_y = y;
    if (state.horizontal == CENTER_TEXT) draw_x -= size.cx / 2;
    if (state.horizontal == RIGHT_TEXT) draw_x -= size.cx;
    if (state.vertical == CENTER_TEXT) draw_y -= size.cy / 2;
    if (state.vertical == BOTTOM_TEXT) draw_y -= size.cy;
    TextOutW(dc, draw_x, draw_y, value.c_str(), static_cast<int>(value.size()));
    SelectObject(dc, old_font);
    DeleteObject(font);
  });
}

void settextstyle(int, int direction, int charsize) {
  state.text_direction = direction;
  state.text_size = max(1, charsize);
}
void settextjustify(int horizontal, int vertical) {
  state.horizontal = horizontal;
  state.vertical = vertical;
}
int textwidth(char* text) {
  lock_guard<mutex> guard(state.lock);
  return measure(text).cx;
}
int textheight(char* text) {
  lock_guard<mutex> guard(state.lock);
  return measure(text).cy;
}
void delay(int milliseconds) {
  this_thread::sleep_for(chrono::milliseconds(max(0, milliseconds)));
}
int kbhit() {
  {
    lock_guard<mutex> guard(state.lock);
    if (state.closed || !state.keys.empty()) return 1;
  }
  return _kbhit() ? 1 : 0;
}
int getch() {
  while (true) {
    {
      lock_guard<mutex> guard(state.lock);
      if (state.closed) return 27;
      if (!state.keys.empty()) {
        const int key = state.keys.front();
        state.keys.pop_front();
        return key;
      }
    }
    if (_kbhit()) return _getch();
    this_thread::sleep_for(chrono::milliseconds(10));
  }
}

bool ismouseclick(int kind) {
  if (kind != WM_LBUTTONDOWN) return false;
  lock_guard<mutex> guard(state.lock);
  return !state.left_clicks.empty();
}
void getmouseclick(int kind, int& x, int& y) {
  x = -1;
  y = -1;
  if (kind != WM_LBUTTONDOWN) return;
  lock_guard<mutex> guard(state.lock);
  if (state.left_clicks.empty()) return;
  const POINT point = state.left_clicks.front();
  state.left_clicks.pop_front();
  x = point.x;
  y = point.y;
}
void clearmouseclick(int kind) {
  if (kind != WM_LBUTTONDOWN) return;
  lock_guard<mutex> guard(state.lock);
  state.left_clicks.clear();
}
int mousex() {
  lock_guard<mutex> guard(state.lock);
  return state.mouse_position.x;
}
int mousey() {
  lock_guard<mutex> guard(state.lock);
  return state.mouse_position.y;
}

void setactivepage(int page) {
  lock_guard<mutex> guard(state.lock);
  state.active_page = max(0, min(1, page));
}
void setvisualpage(int page) {
  HWND window = nullptr;
  bool show = false;
  {
    lock_guard<mutex> guard(state.lock);
    state.visual_page = max(0, min(1, page));
    window = state.window;
    if (window != nullptr) InvalidateRect(window, nullptr, FALSE);
    show = window != nullptr && !state.hidden && !state.shown;
    if (show) state.shown = true;
  }
  if (show) {
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
  }
}
void swapbuffers() {
  HWND window = nullptr;
  bool show = false;
  {
    lock_guard<mutex> guard(state.lock);
    state.visual_page = state.active_page;
    state.active_page = 1 - state.active_page;
    window = state.window;
    if (window != nullptr) InvalidateRect(window, nullptr, FALSE);
    show = window != nullptr && !state.hidden && !state.shown;
    if (show) state.shown = true;
  }
  if (show) {
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
  }
}

void writeimagefile(const char* file, int left, int top, int right, int bottom) {
  if (file == nullptr) file = "output.bmp";
  lock_guard<mutex> guard(state.lock);
  state.last_write_ok = false;
  if (state.surfaces.empty()) return;
  left = max(0, left);
  top = max(0, top);
  right = min(state.width - 1, right);
  bottom = min(state.height - 1, bottom);
  if (right < left || bottom < top) return;
  GdiFlush();
  const int width = right - left + 1;
  const int height = bottom - top + 1;
  const int stride = (width * 3 + 3) & ~3;
  const uint32_t image_size = static_cast<uint32_t>(stride * height);
  BITMAPFILEHEADER file_header{};
  file_header.bfType = 0x4d42;
  file_header.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
  file_header.bfSize = file_header.bfOffBits + image_size;
  BITMAPINFOHEADER info{};
  info.biSize = sizeof(info);
  info.biWidth = width;
  info.biHeight = height;
  info.biPlanes = 1;
  info.biBitCount = 24;
  info.biCompression = BI_RGB;
  info.biSizeImage = image_size;
  ofstream output(filesystem::u8path(file), ios::binary);
  if (!output) return;
  output.write(reinterpret_cast<const char*>(&file_header), sizeof(file_header));
  output.write(reinterpret_cast<const char*>(&info), sizeof(info));
  vector<unsigned char> row(static_cast<size_t>(stride));
  const Surface& surface =
      state.surfaces[static_cast<size_t>(state.visual_page)];
  for (int y = bottom; y >= top; --y) {
    fill(row.begin(), row.end(), 0);
    for (int x = 0; x < width; ++x) {
      const uint32_t pixel =
          surface.pixels[static_cast<size_t>(y * state.width + left + x)];
      row[static_cast<size_t>(x * 3)] = static_cast<unsigned char>(pixel);
      row[static_cast<size_t>(x * 3 + 1)] =
          static_cast<unsigned char>(pixel >> 8);
      row[static_cast<size_t>(x * 3 + 2)] =
          static_cast<unsigned char>(pixel >> 16);
    }
    output.write(reinterpret_cast<const char*>(row.data()), stride);
    if (!output) return;
  }
  output.close();
  state.last_write_ok = static_cast<bool>(output);
}

bool gfx_last_write_ok() {
  lock_guard<mutex> guard(state.lock);
  return state.last_write_ok;
}

bool gfx_window_closed() {
  lock_guard<mutex> guard(state.lock);
  return state.closed;
}
