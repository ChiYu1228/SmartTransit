#include "Canvas.h"


namespace smarttransit::desktop {
namespace {

Gdiplus::Color paint(COLORREF c)
{
    return Gdiplus::Color(GetRValue(c), GetGValue(c), GetBValue(c));
}

// CDC 负责双缓冲和矩形填充。曲线和文字在同一个 DC 上做抗锯齿。
void prepare(Gdiplus::Graphics& g, double scale, int inset)
{
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.TranslateTransform(float(inset*scale),0);
    g.ScaleTransform(static_cast<float>(scale), static_cast<float>(scale));
}

std::vector<Gdiplus::PointF> convert(const Path& path)
{
    std::vector<Gdiplus::PointF> points;
    points.reserve(path.size());
    for (const auto& p : path) points.emplace_back(static_cast<float>(p.x), static_cast<float>(p.y));
    return points;
}

} // namespace

COLORREF lineColor(const std::string& number)
{
    const COLORREF colors[] = {RGB(0,130,98), RGB(35,89,200), RGB(218,71,30), RGB(135,70,181),
                               RGB(184,82,2), RGB(0,112,141), RGB(183,48,92), RGB(79,82,163),
                               RGB(0,109,207), RGB(147,53,97)};
    unsigned index = 0;
    for (unsigned char ch : number) {
        if (ch >= '0' && ch <= '9') index = index * 10 + ch - '0';
    }
    return index == 0 ? blue : colors[(index - 1) % 10];
}

Canvas::Canvas(CDC& context, CSize size, std::vector<HitArea>& areas, int hot)
    : dc(context), hits(areas), scale(std::min({size.cx/1220.,size.cy/760.,1.+size.cy/3300.})),
      w(pixel(size.cx / scale)), h(pixel(size.cy / scale)), hover(hot)
{
    dc.SetBkMode(TRANSPARENT);
    areas.clear();
}

void Canvas::hit(int x, int y, int width, int height, int action)
{
    hits.push_back({CRect(screenX(x), px(y), screenX(x+width), px(y+height)), action});
}

void Canvas::box(int x, int y, int width, int height, COLORREF color, int radius)
{
    if (width < 1 || height < 1) return;
    if (!radius) {
        dc.FillSolidRect(screenX(x), px(y), screenX(x+width)-screenX(x), px(y+height)-px(y), color);
        return;
    }
    Gdiplus::Graphics g(dc.GetSafeHdc());
    prepare(g, scale, inset);
    Gdiplus::SolidBrush fill(paint(color));
    int d = std::min({2*radius, width, height});
    Gdiplus::GraphicsPath shape;
    shape.AddArc(x, y, d, d, 180.0f, 90.0f);
    shape.AddArc(x+width-d, y, d, d, 270.0f, 90.0f);
    shape.AddArc(x+width-d, y+height-d, d, d, 0.0f, 90.0f);
    shape.AddArc(x, y+height-d, d, d, 90.0f, 90.0f);
    shape.CloseFigure();
    g.FillPath(&fill, &shape);
}

void Canvas::dot(double x, double y, double radius, COLORREF color)
{
    Gdiplus::Graphics g(dc.GetSafeHdc());
    prepare(g, scale, inset);
    Gdiplus::SolidBrush fill(paint(color));
    float d = static_cast<float>(2*radius);
    g.FillEllipse(&fill, static_cast<float>(x-radius), static_cast<float>(y-radius), d, d);
}

void Canvas::stroke(double x, double y, double x2, double y2, COLORREF color, double size)
{
    if (size == 1 && (x == x2 || y == y2)) {
        int left = screenX(std::min(x,x2)), top = px(std::min(y,y2));
        dc.FillSolidRect(left, top, std::max(1,std::abs(px(x2)-px(x))),
                          std::max(1,std::abs(px(y2)-px(y))), color);
    } else path({{x,y},{x2,y2}}, color, size);
}

void Canvas::path(const Path& path, COLORREF color, double width, bool dashed)
{
    if (path.size() < 2) return;
    Gdiplus::Graphics g(dc.GetSafeHdc());
    prepare(g, scale, inset);
    auto points = convert(path);
    Gdiplus::Pen pen(paint(color), static_cast<float>(width));
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    pen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapRound);
    if (dashed) pen.SetDashStyle(Gdiplus::DashStyleDot);
    g.DrawLines(&pen, points.data(), static_cast<int>(points.size()));
}

void Canvas::polygon(const Path& path, COLORREF color)
{
    if (path.size() < 3) return;
    Gdiplus::Graphics g(dc.GetSafeHdc());
    prepare(g, scale, inset);
    auto points = convert(path);
    Gdiplus::SolidBrush fill(paint(color));
    g.FillPolygon(&fill, points.data(), static_cast<int>(points.size()));
}

void Canvas::text(int x, int y, int width, int height, const CString& label, int size,
                  COLORREF color, bool bold, UINT align)
{
    if (width < 1 || height < 1 || label.IsEmpty()) return;
    Gdiplus::Graphics g(dc.GetSafeHdc());
    g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
    int style=bold?Gdiplus::FontStyleBold:Gdiplus::FontStyleRegular;
    Gdiplus::Font font(&family_,float(std::max(11,px(size))),style,Gdiplus::UnitPixel);
    Gdiplus::SolidBrush brush(paint(color));
    Gdiplus::StringFormat fmt(Gdiplus::StringFormat::GenericTypographic());
    fmt.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);
    fmt.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
    fmt.SetLineAlignment(Gdiplus::StringAlignmentCenter);
    if (align==DT_CENTER) fmt.SetAlignment(Gdiplus::StringAlignmentCenter);
    if (align==DT_RIGHT) fmt.SetAlignment(Gdiplus::StringAlignmentFar);
    Gdiplus::RectF rect(float(screenX(x)),float(px(y)),float(px(width)),float(px(height)));
    g.DrawString(label,-1,&font,rect,&fmt,&brush);
}

void Canvas::button(int x, int y, int width, int height, const CString& label, int action, bool active)
{
    bool hot=hover==action;
    int down=(hot && pressed==action)?1:0;
    auto fill=active?(hot?RGB(17,70,178):blue):(hot?ice:paper);
    box(x+down,y+down,width-2*down,height-2*down,fill,9);
    text(x+5,y+down,width-10,height,label,15,active?white:(hot?blue:ink),false,DT_CENTER);
    hit(x, y, width, height, action);
}

void Canvas::chevron(int x, int y, COLORREF color, bool right)
{
    if (right) path({{x-2.,y-5.},{x+3.,y+0.},{x-2.,y+5.}}, color, 1.7);
    else path({{x-5.,y-2.},{x+0.,y+3.},{x+5.,y-2.}}, color, 1.7);
}

void Canvas::bus(double x, double y, double size, COLORREF color)
{
    const double s = size / 24;
    const int left = pixel(x-9*s), top = pixel(y-10*s);
    box(left, top, pixel(18*s), pixel(19*s), color, pixel(4*s));
    box(left+pixel(s*2), top+pixel(4*s), pixel(14*s), pixel(8*s), white, pixel(1.4*s));
    stroke(x-s*3, y-8*s, x+3*s, y-8*s, white, s*1.35);
    for (int sign : {-1,1}) {
        dot(x+sign*5.5*s, y+5.6*s, 1.55*s, white);
        stroke(x+sign*5.5*s, y+8*s, x+sign*5.5*s, y+10*s, color, 3*s);
    }
}

void Canvas::badge(int x, int y, int width, const std::string& name, int height)
{
    box(x, y, width, height, lineColor(name), 6);
    text(x+3, y, width-6, height, wide(name), height > 34 ? 21 : 15, white, true, DT_CENTER);
}

void Canvas::clock(int x, int y, COLORREF color)
{
    dot(x,y,9,color);
    dot(x,y,7.4,white);
    path({{x+0.,y-4.},{x+0.,y+0.},{x+3.5,y+2.}}, color, 1.6);
}

} // namespace smarttransit::desktop
