#pragma once

#include "InputDialog.h"
#include "RouteGeometry.h"
#include <algorithm>
#include <cmath>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>

namespace smarttransit::desktop {

constexpr COLORREF paper = RGB(244, 246, 250);
constexpr COLORREF white = RGB(255, 255, 255);
constexpr COLORREF ink = RGB(23, 34, 48);
constexpr COLORREF soft = RGB(98, 111, 133);
constexpr COLORREF line = RGB(223, 228, 233);
constexpr COLORREF blue = RGB(31, 95, 224);
constexpr COLORREF ice = RGB(237, 244, 255);
constexpr COLORREF green = RGB(1, 129, 92);
constexpr COLORREF red = RGB(203, 60, 38);
constexpr COLORREF amber = RGB(170, 89, 15);

using Point = DiagramPoint;
using Path = std::vector<Point>;
inline int pixel(double value) { return static_cast<int>(std::lround(value)); }
COLORREF lineColor(const std::string& number);

struct HitArea {
    CRect rect;
    int action;
};

// 绘图和鼠标用同一倍率换算。始终按窗口的实际像素绘制，不拉伸位图。
class Canvas {
public:
    Canvas(CDC& dc, CSize size, std::vector<HitArea>& areas, int hover);
    CDC& dc;
    std::vector<HitArea>& hits;
    const double scale;
    int w, h, hover, pressed=0;
    int inset = 0; // 导航栏右侧的内容区使用局部坐标
    int screenX(double x) const { return px(x+inset); }
    int px(double x) const { return pixel(x * scale); }
    void hit(int x, int y, int w, int h, int action);
    void box(int x, int y, int w, int h, COLORREF color, int radius = 0);
    void dot(double x, double y, double radius, COLORREF color);
    void stroke(double x, double y, double x2, double y2, COLORREF color, double size = 1);
    void path(const Path& points, COLORREF color, double size, bool dashed = false);
    void polygon(const Path& points, COLORREF color);
    void text(int x, int y, int w, int h, const CString& label, int size = 16,
              COLORREF color = ink, bool bold = false, UINT align = DT_LEFT);
    void button(int x, int y, int w, int h, const CString& label, int action, bool active = false);
    void chevron(int x, int y, COLORREF color = soft, bool right = false);
    void bus(double x, double y, double size, COLORREF color);
    void badge(int x, int y, int width, const std::string& name, int height = 25);
    void clock(int x, int y, COLORREF color = soft);

private:
    Gdiplus::FontFamily family_{L"Microsoft YaHei UI"};
};

} // namespace smarttransit::desktop
