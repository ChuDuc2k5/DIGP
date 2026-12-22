#pragma once

#include <climits>
#include <cstddef>

#define BLACK 0
#define BLUE 1
#define GREEN 2
#define CYAN 3
#define RED 4
#define MAGENTA 5
#define BROWN 6
#define LIGHTGRAY 7
#define DARKGRAY 8
#define LIGHTBLUE 9
#define LIGHTGREEN 10
#define LIGHTCYAN 11
#define LIGHTRED 12
#define LIGHTMAGENTA 13
#define YELLOW 14
#define WHITE 15

#define SOLID_FILL 1
#define SOLID_LINE 0
#define LEFT_TEXT 0
#define CENTER_TEXT 1
#define RIGHT_TEXT 2
#define BOTTOM_TEXT 0
#define TOP_TEXT 2
#define DEFAULT_FONT 0
#define SEMIBOLD_FONT 1

#ifndef WM_LBUTTONDOWN
#define WM_LBUTTONDOWN 0x0201
#endif

#ifndef COLOR
#define COLOR(r, g, b) (0x04000000 | ((r) & 0xff) | (((g) & 0xff) << 8) | (((b) & 0xff) << 16))
#endif

void initwindow(int w, int h, const char* title = "Windows BGI",
                int left = 0, int top = 0, bool dbflag = false,
                bool closeflag = true);
void closegraph();
void cleardevice();
int getmaxx();
int getmaxy();
void setcolor(int color);
int getcolor();
void setbkcolor(int color);
void setfillstyle(int pattern, int color);
void setlinestyle(int style, unsigned pattern, int thickness);
void line(int x1, int y1, int x2, int y2);
void rectangle(int left, int top, int right, int bottom);
void bar(int left, int top, int right, int bottom);
// DIGP extensions: anti-aliased rounded rectangles in logical coordinates.
// fillroundrect uses the current fill color and outlines with the current color.
void roundrect(int left, int top, int right, int bottom, int radius);
void fillroundrect(int left, int top, int right, int bottom, int radius);
void fillroundrect_alpha(int left, int top, int right, int bottom, int radius,
                         int alpha);
void circle(int x, int y, int radius);
void fillellipse(int x, int y, int xradius, int yradius);
void outtextxy(int x, int y, char* text);
void settextstyle(int font, int direction, int charsize);
void settextjustify(int horizontal, int vertical);
int textwidth(char* text);
int textheight(char* text);
// DIGP extensions: restrict subsequent drawing to a logical rectangle.
void setcliprect(int left, int top, int right, int bottom);
void clearcliprect();
void delay(int milliseconds);
int getch();
int kbhit();
bool ismouseclick(int kind);
void getmouseclick(int kind, int& x, int& y);
void clearmouseclick(int kind);
int mousex();
int mousey();
void setactivepage(int page);
void setvisualpage(int page);
void swapbuffers();
void writeimagefile(const char* file = NULL, int left = 0, int top = 0,
                    int right = INT_MAX, int bottom = INT_MAX);
bool gfx_last_write_ok();
bool gfx_window_closed();
// DIGP extension: returns true once after the client surface is recreated.
bool gfx_consume_resized();
