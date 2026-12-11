#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <propidl.h>
#include <gdiplus.h>
extern "C" int _getch(void);
extern "C" int _kbhit(void);

#include "graphics.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using namespace std;
using namespace Gdiplus;

namespace {
struct Surface {
  HDC dc = nullptr;
  HBITMAP bitmap = nullptr;
  HGDIOBJ old_bitmap = nullptr;
  uint32_t* pixels = nullptr;
};
struct State {
  int width = 1100, height = 720, client_width = 1100, client_height = 720;
  int color = WHITE, background = BLACK, fill_color = WHITE;
  int line_style = SOLID_LINE, thickness = 1;
  int text_size = 1, text_font = DEFAULT_FONT, text_direction = 0;
  int horizontal = LEFT_TEXT, vertical = TOP_TEXT;
  int active_page = 0, visual_page = 0;
  bool double_buffered = false, allow_close = true, hidden = false;
  bool shown = false, ready = false, resized = false, closed = true;
  bool last_write_ok = false;
  bool clip_enabled = false;
  RectF clip_rect;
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
ULONG_PTR gdiplus_token = 0;

COLORREF palette_color(int color) {
  static const COLORREF palette[16] = {
      RGB(0, 0, 0), RGB(0, 0, 170), RGB(0, 170, 0), RGB(0, 170, 170),
      RGB(170, 0, 0), RGB(170, 0, 170), RGB(170, 85, 0), RGB(170, 170, 170),
      RGB(85, 85, 85), RGB(85, 85, 255), RGB(85, 255, 85), RGB(85, 255, 255),
      RGB(255, 85, 85), RGB(255, 85, 255), RGB(255, 255, 85), RGB(255, 255, 255)};
  if ((color & 0x04000000) != 0)
    return RGB(color & 0xff, (color >> 8) & 0xff, (color >> 16) & 0xff);
  return palette[max(0, min(15, color))];
}
Color gfx_color(int color, int alpha = 255) {
  const COLORREF value = palette_color(color);
  return Color(static_cast<BYTE>(max(0, min(255, alpha))), GetRValue(value),
               GetGValue(value), GetBValue(value));
}
wstring utf8(const char* text) {
  if (text == nullptr || *text == '\0') return L"";
  const int count = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
  if (count <= 1) return L"";
  vector<wchar_t> buffer(static_cast<size_t>(count));
  MultiByteToWideChar(CP_UTF8, 0, text, -1, buffer.data(), count);
  return wstring(buffer.data());
}
void transform_values(float& scale, float& offset_x, float& offset_y) {
  scale = min(static_cast<float>(state.client_width) / state.width,
              static_cast<float>(state.client_height) / state.height);
  offset_x = (state.client_width - state.width * scale) * 0.5f;
  offset_y = (state.client_height - state.height * scale) * 0.5f;
}
void configure(Graphics& graphics) {
  graphics.SetSmoothingMode(SmoothingModeAntiAlias);
  graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
  graphics.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
  float scale, offset_x, offset_y;
  transform_values(scale, offset_x, offset_y);
  graphics.TranslateTransform(offset_x, offset_y);
  graphics.ScaleTransform(scale, scale);
  if (state.clip_enabled)
    graphics.SetClip(state.clip_rect, CombineModeReplace);
}
Surface& active_surface() {
  return state.surfaces[static_cast<size_t>(state.active_page)];
}
void destroy_surfaces() {
  for (Surface& surface : state.surfaces) {
    if (surface.dc != nullptr && surface.old_bitmap != nullptr)
      SelectObject(surface.dc, surface.old_bitmap);
    if (surface.bitmap != nullptr) DeleteObject(surface.bitmap);
    if (surface.dc != nullptr) DeleteDC(surface.dc);
  }
  state.surfaces.clear();
}
void create_surfaces(int width, int height) {
  vector<Surface> old_surfaces = move(state.surfaces);
  const int old_width = state.client_width;
  const int old_height = state.client_height;
  state.client_width = max(1, width);
  state.client_height = max(1, height);
  BITMAPINFO info{};
  info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = state.client_width;
  info.bmiHeader.biHeight = -state.client_height;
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
    RECT bounds{0, 0, state.client_width, state.client_height};
    HBRUSH brush = CreateSolidBrush(palette_color(state.background));
    FillRect(surface.dc, &bounds, brush);
    DeleteObject(brush);
  }
  if (!old_surfaces.empty()) {
    const float old_scale = min(static_cast<float>(old_width) / state.width,
                                static_cast<float>(old_height) / state.height);
    const float new_scale = min(static_cast<float>(state.client_width) / state.width,
                                static_cast<float>(state.client_height) / state.height);
    const int old_x = static_cast<int>((old_width - state.width * old_scale) * 0.5f);
    const int old_y = static_cast<int>((old_height - state.height * old_scale) * 0.5f);
    const int new_x = static_cast<int>((state.client_width - state.width * new_scale) * 0.5f);
    const int new_y = static_cast<int>((state.client_height - state.height * new_scale) * 0.5f);
    SetStretchBltMode(state.surfaces[0].dc, HALFTONE);
    SetStretchBltMode(state.surfaces[1].dc, HALFTONE);
    for (size_t i = 0; i < state.surfaces.size(); ++i)
      StretchBlt(state.surfaces[i].dc, new_x, new_y,
                 static_cast<int>(state.width * new_scale),
                 static_cast<int>(state.height * new_scale), old_surfaces[i].dc,
                 old_x, old_y, static_cast<int>(state.width * old_scale),
                 static_cast<int>(state.height * old_scale), SRCCOPY);
    for (Surface& surface : old_surfaces) {
      if (surface.dc != nullptr && surface.old_bitmap != nullptr)
        SelectObject(surface.dc, surface.old_bitmap);
      if (surface.bitmap != nullptr) DeleteObject(surface.bitmap);
      if (surface.dc != nullptr) DeleteDC(surface.dc);
    }
  }
  ReleaseDC(nullptr, screen);
}
void request_paint() {
  if (!state.double_buffered && state.active_page == state.visual_page &&
      state.window != nullptr)
    InvalidateRect(state.window, nullptr, FALSE);
}
template <typename Draw>
void draw_locked(Draw draw) {
  lock_guard<mutex> guard(state.lock);
  if (state.surfaces.empty()) return;
  Graphics graphics(active_surface().dc);
  configure(graphics);
  draw(graphics);
  graphics.Flush(FlushIntentionSync);
  request_paint();
}
void rounded_path(GraphicsPath& path, int left, int top, int right, int bottom,
                  int radius) {
  const REAL width = static_cast<REAL>(right - left);
  const REAL height = static_cast<REAL>(bottom - top);
  const REAL d = min(static_cast<REAL>(max(0, radius) * 2), min(width, height));
  if (d <= 0.0f) {
    path.AddRectangle(RectF(static_cast<REAL>(left), static_cast<REAL>(top), width, height));
  } else {
    path.AddArc(static_cast<REAL>(left), static_cast<REAL>(top), d, d, 180, 90);
    path.AddArc(static_cast<REAL>(right) - d, static_cast<REAL>(top), d, d, 270, 90);
    path.AddArc(static_cast<REAL>(right) - d, static_cast<REAL>(bottom) - d, d, d, 0, 90);
    path.AddArc(static_cast<REAL>(left), static_cast<REAL>(bottom) - d, d, d, 90, 90);
    path.CloseFigure();
  }
}
bool logical_point(int x, int y, POINT& result) {
  float scale, offset_x, offset_y;
  transform_values(scale, offset_x, offset_y);
  if (x < offset_x || y < offset_y || x >= offset_x + state.width * scale ||
      y >= offset_y + state.height * scale)
    return false;
  result.x = static_cast<LONG>((x - offset_x) / scale);
  result.y = static_cast<LONG>((y - offset_y) / scale);
  return true;
}
void enable_dpi_awareness() {
  HMODULE user32 = GetModuleHandleW(L"user32.dll");
  using SetContext = BOOL(WINAPI*)(HANDLE);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcast-function-type"
  const auto set_context = reinterpret_cast<SetContext>(
      GetProcAddress(user32, "SetProcessDpiAwarenessContext"));
  if (set_context != nullptr && set_context(reinterpret_cast<HANDLE>(-4))) return;
  using SetAware = BOOL(WINAPI*)();
  const auto set_aware = reinterpret_cast<SetAware>(
      GetProcAddress(user32, "SetProcessDPIAware"));
#pragma GCC diagnostic pop
  if (set_aware != nullptr) set_aware();
}
UINT system_dpi() {
  using GetDpi = UINT(WINAPI*)();
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcast-function-type"
  const auto get_dpi = reinterpret_cast<GetDpi>(
      GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForSystem"));
#pragma GCC diagnostic pop
  return get_dpi == nullptr ? 96U : get_dpi();
}
void adjust_window_rect_for_dpi(RECT& rect, DWORD style, UINT dpi) {
  using AdjustForDpi = BOOL(WINAPI*)(LPRECT, DWORD, BOOL, DWORD, UINT);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wcast-function-type"
  const auto adjust = reinterpret_cast<AdjustForDpi>(
      GetProcAddress(GetModuleHandleW(L"user32.dll"), "AdjustWindowRectExForDpi"));
#pragma GCC diagnostic pop
  if (adjust != nullptr)
    adjust(&rect, style, FALSE, 0, dpi);
  else
    AdjustWindowRectEx(&rect, style, FALSE, 0);
}

float hidden_scale();

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam,
                             LPARAM lparam) {
  if (message == WM_ERASEBKGND) return 1;
  if (message == WM_PAINT) {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(window, &paint);
    lock_guard<mutex> guard(state.lock);
    if (!state.surfaces.empty())
      BitBlt(dc, 0, 0, state.client_width, state.client_height,
             state.surfaces[static_cast<size_t>(state.visual_page)].dc, 0, 0,
             SRCCOPY);
    EndPaint(window, &paint);
    return 0;
  }
  if (message == WM_SIZE && wparam != SIZE_MINIMIZED) {
    const int width = LOWORD(lparam), height = HIWORD(lparam);
    if (width > 0 && height > 0) {
      lock_guard<mutex> guard(state.lock);
      if (width != state.client_width || height != state.client_height) {
        create_surfaces(width, height);
        if (state.ready) state.resized = true;
      }
    }
    InvalidateRect(window, nullptr, FALSE);
    return 0;
  }
  if (message == WM_DPICHANGED) {
    const RECT* rect = reinterpret_cast<const RECT*>(lparam);
    SetWindowPos(window, nullptr, rect->left, rect->top, rect->right - rect->left,
                 rect->bottom - rect->top, SWP_NOACTIVATE | SWP_NOZORDER);
    return 0;
  }
  if (message == WM_LBUTTONDOWN || message == WM_MOUSEMOVE) {
    lock_guard<mutex> guard(state.lock);
    POINT point{};
    const int x = static_cast<int>(static_cast<short>(LOWORD(lparam)));
    const int y = static_cast<int>(static_cast<short>(HIWORD(lparam)));
    const bool inside = logical_point(x, y, point);
    if (message == WM_LBUTTONDOWN) {
      if (inside) state.left_clicks.push_back(point);
    } else {
      state.mouse_position = inside ? point : POINT{-1, -1};
    }
    return 0;
  }
  if (message == WM_CHAR) {
    lock_guard<mutex> guard(state.lock);
    state.keys.push_back(static_cast<int>(wparam));
    return 0;
  }
  if (message == WM_CLOSE) {
    bool allow_close;
    {
      lock_guard<mutex> guard(state.lock);
      allow_close = state.allow_close;
    }
    if (!allow_close && wparam != 1) return 0;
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
  const UINT dpi = hidden ? 96U : system_dpi();
  const float snapshot_scale = hidden ? hidden_scale() : 1.0f;
  const int client_width = hidden
      ? max(1, static_cast<int>(lround(state.width * snapshot_scale)))
      : MulDiv(state.width, dpi, 96);
  const int client_height = hidden
      ? max(1, static_cast<int>(lround(state.height * snapshot_scale)))
      : MulDiv(state.height, dpi, 96);
  RECT rect{0, 0, client_width, client_height};
  adjust_window_rect_for_dpi(rect, WS_OVERLAPPEDWINDOW, dpi);
  const wstring wide_title = utf8(title.c_str());
  HWND window = CreateWindowW(class_name, wide_title.c_str(), WS_OVERLAPPEDWINDOW,
      left, top, rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr,
      instance, nullptr);
  {
    lock_guard<mutex> guard(state.lock);
    state.window = window;
    if (state.surfaces.empty()) create_surfaces(client_width, client_height);
    state.shown = !hidden && !state.double_buffered;
    state.ready = true;
    state.resized = false;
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
Font make_font(REAL scale = 1.0f) {
  // BGI's integer scale is far too coarse for UI typography.  Keep body copy
  // at 15 px and make the next step a true 20 px heading.
  const REAL size = static_cast<REAL>(state.text_size <= 1
                                          ? 15
                                          : 20 + (state.text_size - 2) * 5);
  const INT style = state.text_font == SEMIBOLD_FONT ? FontStyleBold : FontStyleRegular;
  return Font(L"Segoe UI", size * scale, style, UnitPixel);
}
SizeF measure_text(const char* text) {
  if (state.surfaces.empty()) return SizeF();
  Graphics graphics(active_surface().dc);
  graphics.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
  float scale, offset_x, offset_y;
  transform_values(scale, offset_x, offset_y);
  Font font = make_font(scale);
  RectF bounds;
  const wstring value = utf8(text);
  StringFormat format(StringFormat::GenericTypographic());
  format.SetFormatFlags(format.GetFormatFlags() | StringFormatFlagsNoWrap);
  graphics.MeasureString(value.c_str(), static_cast<INT>(value.size()), &font,
                         PointF(0.0f, 0.0f), &format, &bounds);
  return SizeF(bounds.Width / scale, bounds.Height / scale);
}

float hidden_scale() {
  const char* value = getenv("DIGP_GFX_SCALE");
  if (value == nullptr || *value == '\0') return 1.0f;
  char* end = nullptr;
  const float scale = strtof(value, &end);
  return end != value && *end == '\0' && isfinite(scale) && scale > 0.0f
             ? scale : 1.0f;
}
}  // namespace

void initwindow(int w, int h, const char* title, int left, int top, bool dbflag,
                bool closeflag) {
  closegraph();
  enable_dpi_awareness();
  if (gdiplus_token == 0) {
    GdiplusStartupInput input;
    GdiplusStartup(&gdiplus_token, &input, nullptr);
  }
  {
    lock_guard<mutex> guard(state.lock);
    state.width = max(1, w); state.height = max(1, h);
    state.client_width = state.width; state.client_height = state.height;
    state.double_buffered = dbflag; state.allow_close = closeflag;
    state.hidden = false; state.shown = false; state.ready = false;
    state.resized = false; state.closed = false; state.clip_enabled = false;
    state.active_page = dbflag ? 1 : 0; state.visual_page = 0;
    state.left_clicks.clear(); state.mouse_position = {-1, -1}; state.keys.clear();
  }
  const char* value = getenv("DIGP_GFX_HIDDEN");
  const bool hidden = value != nullptr && string(value) == "1";
  { lock_guard<mutex> guard(state.lock); state.hidden = hidden; }
  state.window_thread = thread(window_main, title == nullptr ? "Windows BGI" : title,
                               left, top, hidden);
  unique_lock<mutex> guard(state.lock);
  state.condition.wait(guard, [] { return state.ready; });
}
void closegraph() {
  HWND window;
  { lock_guard<mutex> guard(state.lock); window = state.window; }
  if (window != nullptr) PostMessageW(window, WM_CLOSE, 1, 0);
  if (state.window_thread.joinable()) state.window_thread.join();
  lock_guard<mutex> guard(state.lock);
  destroy_surfaces(); state.closed = true; state.ready = false;
}
void cleardevice() {
  lock_guard<mutex> guard(state.lock);
  if (state.surfaces.empty()) return;
  RECT bounds{0, 0, state.client_width, state.client_height};
  HBRUSH brush = CreateSolidBrush(palette_color(state.background));
  FillRect(active_surface().dc, &bounds, brush); DeleteObject(brush); request_paint();
}
int getmaxx() { return max(0, state.width - 1); }
int getmaxy() { return max(0, state.height - 1); }
void setcolor(int color) { state.color = color; }
int getcolor() { return state.color; }
void setbkcolor(int color) { state.background = color; }
void setfillstyle(int, int color) { state.fill_color = color; }
void setlinestyle(int style, unsigned, int thickness) {
  state.line_style = style; state.thickness = max(1, thickness);
}
void line(int x1, int y1, int x2, int y2) {
  draw_locked([=](Graphics& graphics) {
    Pen pen(gfx_color(state.color), static_cast<REAL>(state.thickness));
    pen.SetDashStyle(state.line_style == SOLID_LINE ? DashStyleSolid : DashStyleDash);
    pen.SetStartCap(LineCapRound); pen.SetEndCap(LineCapRound);
    graphics.DrawLine(&pen, x1, y1, x2, y2);
  });
}
void rectangle(int left, int top, int right, int bottom) {
  draw_locked([=](Graphics& graphics) {
    Pen pen(gfx_color(state.color), static_cast<REAL>(state.thickness));
    graphics.DrawRectangle(&pen, left, top, right - left, bottom - top);
  });
}
void bar(int left, int top, int right, int bottom) {
  draw_locked([=](Graphics& graphics) {
    SolidBrush brush(gfx_color(state.fill_color));
    graphics.FillRectangle(&brush, left, top, right - left, bottom - top);
  });
}
void roundrect(int left, int top, int right, int bottom, int radius) {
  draw_locked([=](Graphics& graphics) {
    GraphicsPath path;
    rounded_path(path, left, top, right, bottom, radius);
    Pen pen(gfx_color(state.color), static_cast<REAL>(state.thickness));
    graphics.DrawPath(&pen, &path);
  });
}
void fillroundrect_alpha(int left, int top, int right, int bottom, int radius,
                         int alpha) {
  draw_locked([=](Graphics& graphics) {
    GraphicsPath path;
    rounded_path(path, left, top, right, bottom, radius);
    SolidBrush brush(gfx_color(state.fill_color, alpha));
    Pen pen(gfx_color(state.color, alpha), static_cast<REAL>(state.thickness));
    graphics.FillPath(&brush, &path); graphics.DrawPath(&pen, &path);
  });
}
void fillroundrect(int left, int top, int right, int bottom, int radius) {
  fillroundrect_alpha(left, top, right, bottom, radius, 255);
}
void circle(int x, int y, int radius) {
  draw_locked([=](Graphics& graphics) {
    Pen pen(gfx_color(state.color), static_cast<REAL>(state.thickness));
    graphics.DrawEllipse(&pen, x - radius, y - radius, radius * 2, radius * 2);
  });
}
void fillellipse(int x, int y, int xradius, int yradius) {
  draw_locked([=](Graphics& graphics) {
    Pen pen(gfx_color(state.color), static_cast<REAL>(state.thickness));
    SolidBrush brush(gfx_color(state.fill_color));
    graphics.FillEllipse(&brush, x - xradius, y - yradius, xradius * 2, yradius * 2);
    graphics.DrawEllipse(&pen, x - xradius, y - yradius, xradius * 2, yradius * 2);
  });
}
void outtextxy(int x, int y, char* text) {
  draw_locked([=](Graphics& graphics) {
    const wstring value = utf8(text);
    Font font = make_font(); RectF bounds;
    StringFormat format(StringFormat::GenericTypographic());
    format.SetFormatFlags(format.GetFormatFlags() | StringFormatFlagsNoWrap);
    graphics.MeasureString(value.c_str(), static_cast<INT>(value.size()), &font,
                           PointF(0.0f, 0.0f), &format, &bounds);
    REAL draw_x = static_cast<REAL>(x), draw_y = static_cast<REAL>(y);
    if (state.horizontal == CENTER_TEXT) draw_x -= bounds.Width * 0.5f;
    if (state.horizontal == RIGHT_TEXT) draw_x -= bounds.Width;
    if (state.vertical == CENTER_TEXT) draw_y -= bounds.Height * 0.5f;
    if (state.vertical == BOTTOM_TEXT) draw_y -= bounds.Height;
    SolidBrush brush(gfx_color(state.color));
    graphics.DrawString(value.c_str(), static_cast<INT>(value.size()), &font,
                        PointF(draw_x, draw_y), &format, &brush);
  });
}
void settextstyle(int font, int direction, int charsize) {
  state.text_font = font; state.text_direction = direction;
  state.text_size = max(1, charsize);
}
void settextjustify(int horizontal, int vertical) {
  state.horizontal = horizontal; state.vertical = vertical;
}
int textwidth(char* text) {
  lock_guard<mutex> guard(state.lock);
  return static_cast<int>(ceil(measure_text(text).Width));
}
int textheight(char* text) {
  lock_guard<mutex> guard(state.lock);
  return static_cast<int>(ceil(measure_text(text).Height));
}
void setcliprect(int left, int top, int right, int bottom) {
  lock_guard<mutex> guard(state.lock);
  state.clip_enabled = true;
  state.clip_rect = RectF(static_cast<REAL>(left), static_cast<REAL>(top),
                         static_cast<REAL>(max(0, right - left)),
                         static_cast<REAL>(max(0, bottom - top)));
}
void clearcliprect() {
  lock_guard<mutex> guard(state.lock);
  state.clip_enabled = false;
}
void delay(int milliseconds) {
  this_thread::sleep_for(chrono::milliseconds(max(0, milliseconds)));
}
int kbhit() {
  { lock_guard<mutex> guard(state.lock); if (state.closed || !state.keys.empty()) return 1; }
  return _kbhit() ? 1 : 0;
}
int getch() {
  while (true) {
    { lock_guard<mutex> guard(state.lock);
      if (state.closed) return 27;
      if (!state.keys.empty()) { const int key = state.keys.front(); state.keys.pop_front(); return key; }
    }
    if (_kbhit()) return _getch();
    this_thread::sleep_for(chrono::milliseconds(10));
  }
}
bool ismouseclick(int kind) {
  if (kind != WM_LBUTTONDOWN) return false;
  lock_guard<mutex> guard(state.lock); return !state.left_clicks.empty();
}
void getmouseclick(int kind, int& x, int& y) {
  x = -1; y = -1; if (kind != WM_LBUTTONDOWN) return;
  lock_guard<mutex> guard(state.lock); if (state.left_clicks.empty()) return;
  const POINT point = state.left_clicks.front(); state.left_clicks.pop_front();
  x = point.x; y = point.y;
}
void clearmouseclick(int kind) {
  if (kind != WM_LBUTTONDOWN) return;
  lock_guard<mutex> guard(state.lock); state.left_clicks.clear();
}
int mousex() { lock_guard<mutex> guard(state.lock); return state.mouse_position.x; }
int mousey() { lock_guard<mutex> guard(state.lock); return state.mouse_position.y; }
void setactivepage(int page) {
  lock_guard<mutex> guard(state.lock); state.active_page = max(0, min(1, page));
}
void setvisualpage(int page) {
  HWND window; bool show;
  { lock_guard<mutex> guard(state.lock);
    state.visual_page = max(0, min(1, page)); window = state.window;
    if (window != nullptr) InvalidateRect(window, nullptr, FALSE);
    show = window != nullptr && !state.hidden && !state.shown;
    if (show) state.shown = true;
  }
  if (show) { ShowWindow(window, SW_SHOW); UpdateWindow(window); }
}
void swapbuffers() {
  HWND window; bool show;
  { lock_guard<mutex> guard(state.lock);
    state.visual_page = state.active_page; state.active_page = 1 - state.active_page;
    window = state.window;
    if (window != nullptr) InvalidateRect(window, nullptr, FALSE);
    show = window != nullptr && !state.hidden && !state.shown;
    if (show) state.shown = true;
  }
  if (show) { ShowWindow(window, SW_SHOW); UpdateWindow(window); }
}
void writeimagefile(const char* file, int left, int top, int right, int bottom) {
  if (file == nullptr) file = "output.bmp";
  lock_guard<mutex> guard(state.lock); state.last_write_ok = false;
  if (state.surfaces.empty()) return;
  const int source_width = state.client_width;
  const int source_height = state.client_height;
  left = max(0, left); top = max(0, top); right = min(source_width - 1, right);
  bottom = min(source_height - 1, bottom); if (right < left || bottom < top) return;
  GdiFlush();
  const int width = right - left + 1, height = bottom - top + 1;
  const int stride = (width * 3 + 3) & ~3;
  const uint32_t image_size = static_cast<uint32_t>(stride * height);
  BITMAPFILEHEADER file_header{}; file_header.bfType = 0x4d42;
  file_header.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
  file_header.bfSize = file_header.bfOffBits + image_size;
  BITMAPINFOHEADER info{}; info.biSize = sizeof(info); info.biWidth = width;
  info.biHeight = height; info.biPlanes = 1; info.biBitCount = 24;
  info.biCompression = BI_RGB; info.biSizeImage = image_size;
  ofstream output(filesystem::u8path(file), ios::binary); if (!output) return;
  output.write(reinterpret_cast<const char*>(&file_header), sizeof(file_header));
  output.write(reinterpret_cast<const char*>(&info), sizeof(info));
  vector<unsigned char> row(static_cast<size_t>(stride));
  const Surface& surface = state.surfaces[static_cast<size_t>(state.visual_page)];
  for (int y = bottom; y >= top; --y) {
    fill(row.begin(), row.end(), 0);
    for (int x = 0; x < width; ++x) {
      const uint32_t pixel = surface.pixels[static_cast<size_t>(y * state.client_width + left + x)];
      row[static_cast<size_t>(x * 3)] = static_cast<unsigned char>(pixel);
      row[static_cast<size_t>(x * 3 + 1)] = static_cast<unsigned char>(pixel >> 8);
      row[static_cast<size_t>(x * 3 + 2)] = static_cast<unsigned char>(pixel >> 16);
    }
    output.write(reinterpret_cast<const char*>(row.data()), stride); if (!output) return;
  }
  output.close(); state.last_write_ok = static_cast<bool>(output);
}
bool gfx_last_write_ok() { lock_guard<mutex> guard(state.lock); return state.last_write_ok; }
bool gfx_window_closed() { lock_guard<mutex> guard(state.lock); return state.closed; }
bool gfx_consume_resized() {
  lock_guard<mutex> guard(state.lock); const bool value = state.resized;
  state.resized = false; return value;
}
