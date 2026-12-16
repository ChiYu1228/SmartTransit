#include "CityMap.h"
#include <algorithm>

namespace smarttransit::desktop {

// 只缓存不动的街区。缩放时截取同一张底图，线路、车标和文字按当前像素重画。
void CityMap::paintBase(Canvas& c)
{
    // 使用一张固定比例的离线底图。拖动窗口边缘、开合侧栏时只改变取景框。
    constexpr int width=3072, height=2304;
    constexpr double density=1.5; // 每个示意坐标对应的缓存像素
    CDC layer;
    layer.CreateCompatibleDC(&c.dc);
    bool redraw=!base_.GetSafeHandle();
    if (redraw) base_.CreateCompatibleBitmap(&c.dc,width,height);
    auto* old=layer.SelectObject(&base_);
    if (redraw) {
        layer.FillSolidRect(0,0,width,height,RGB(239,242,243));
        std::vector<HitArea> unused;
        Canvas tile(layer,CSize(c.px(c.w+c.inset),c.px(c.h)),unused,0);
        unit_=density/tile.scale;
        origin_={width*.5/tile.scale-500*unit_,height*.5/tile.scale-279*unit_};
        streets(tile);
    }
    double factor=density/view_.zoom;
    int w=pixel(bounds.Width()*factor/pixelRatio_);
    int h=pixel(bounds.Height()*factor/pixelRatio_);
    int x=pixel((width-w)*.5-view_.pan.x*factor);
    int y=pixel((height-h)*.5-view_.pan.y*factor);
    if (x<0 || y<0 || x+w>width || y+h>height)
        c.dc.FillSolidRect(bounds,RGB(239,242,243));
    c.dc.StretchBlt(bounds.left,bounds.top,bounds.Width(),bounds.Height(),&layer,x,y,w,h,SRCCOPY);
    layer.SelectObject(old);
}

void CityMap::streets(Canvas& c)
{
    const COLORREF park=RGB(207,228,207), grove=RGB(191,220,197);
    const COLORREF water=RGB(171,212,236), road=RGB(253,253,250);
    const COLORREF block=RGB(228,232,233);
    auto fill=[&](const Path& shape,COLORREF color){ c.polygon(project(shape),color); };
    auto draw=[&](const Path& p,COLORREF color,double width){ c.path(project(p),color,unit_*width); };

    // 按街区绘制支路。
    for (int k=-10; k<=17; ++k) {
        double x=k*83.+13, y=k*62.+12;
        draw({{x,-540},{x,845}},road,5);
        draw({{-550,y},{522,y}},road,4);
        draw({{520,y+88},{1560,y-120}},road,5);
    }
    for (int i=-2; i<=14; ++i) {
        for (int j=-1; j<=11; ++j) {
            double x=23+i*83., y=22+j*62.;
            if (x>520) y+=88-(x-520)*.2;
            if ((i+2*j)%3==0) continue;
            double dy=x>520 ? -8 : 0;
            fill({{x,y},{x+46,y+dy},{x+46,y+dy+11},{x+16,y+8},{x+16,y+27},{x,y+27}},block);
            draw({{x+59,y+dy},{x+59,y+30+dy}},block,7);
        }
    }

    if (city=="郑州") {
        // 西侧街区、绿地、铁路与郑东新区环路只作定位参照。
        fill({{140,281},{283,281},{282,342},{227,350},{152,327}},park);
        fill({{395,220},{496,224},{463,270},{391,278}},park);
        fill({{558,214},{637,206},{643,249},{585,259}},park);
        fill({{765,394},{914,400},{905,460},{815,450}},park);
        draw({{90,596},{231,431},{304,244},{481,201},{720,206},{870,156},{1050,164}},water,7);
        draw({{112,51},{233,51},{304,39},{460,46},{565,54},{763,22},{882,24}},water,5);
        draw({{-80,357},{329,357},{463,397},{750,395},{1100,378}},RGB(201,207,210),5);
        draw({{234,-160},{316,200},{374,335},{374,444},{294,760}},RGB(203,210,209),6);
        for (int x : {118,325,445,551,681,746,908}) draw({{double(x),-250},{double(x),830}},road,10);
        for (int y : {90,218,314,378,472}) draw({{-150,double(y)},{1200,double(y)}},road,10);
        auto center=project(Point{810,96});
        for (auto r : {77.,70.,55.,49.})
            c.dot(center.x,center.y,r*unit_,r==77||r==55?white:r==49?park:block);
        draw({{815,101},{827,94},{825,78},{852,50},{862,25},{894,-5}},water,9);
        c.dot(center.x,center.y,28*unit_,water);
        for (int k=0; k<5; ++k) {
            draw({{353.+k*7,343},{353.+k*7,403}},RGB(204,208,214),3);
            draw({{900.+k*7,255},{900.+k*7,320}},RGB(204,208,214),3);
        }
    } else {
        fill({{203,-70},{468,-70},{431,109},{329,132},{255,91}},park);
        fill({{282,67},{338,5},{372,28},{333,81}},grove);
        fill({{318,90},{342,57},{375,46},{427,34},{406,72},{371,85}},water);
        fill({{85,165},{88,91},{179,83},{214,121},{180,166}},park);
        fill({{335,278},{390,224},{458,224},{458,339},{422,377},{339,377}},park);
        fill({{645,333},{757,311},{803,359},{734,424},{651,429}},park);
        fill({{792,229},{925,201},{961,249},{907,305},{804,311}},park);
        fill({{-75,502},{123,478},{258,619},{-75,676}},park);
        fill({{678,555},{818,513},{932,555},{988,746},{678,746}},park);
        fill({{115,335},{195,330},{237,388},{188,461},{115,461}},RGB(222,222,235));
        for (int i=0; i<4; ++i)
            draw({{125.+i*18,352},{125.+i*18,382}},RGB(204,206,221),9);
        for (int i=0; i<2; ++i)
            draw({{660,84.+12*i},{760,84.+12*i}},RGB(195,202,205),3);
        for (int i=0; i<5; ++i)
            draw({{669.+19*i,79},{669.+19*i,103}},RGB(195,202,205),2);
        draw({{128,113},{162,113}},white,36);
        draw({{128,113},{162,113}},RGB(158,200,170),28);
        draw({{128,113},{162,113}},park,19);

        std::vector<Path> avenues={
            {{-100,580},{381,99},{381,-100}}, {{-120,368},{331,368},{540,577}},
            {{-50,203},{450,203}}, {{605,639},{1080,164}},
            {{718,-200},{718,259},{1050,591}}, {{-170,496},{445,496}},
            {{618,489},{1110,489}}, {{617,264},{1130,161}},
            {{-80,30},{441,30}}, {{61,-50},{61,850}}, {{-95,257},{305,257}}
        };
        for (const auto& path : avenues) draw(path,RGB(222,224,218),14);
        for (const auto& path : avenues) draw(path,road,11);
        Path river;
        for (double y=-460; y<1060; y+=9)
            river.push_back({532+44*std::sin((y-43)/83)+10*std::sin(y/39),y});
        draw(river,RGB(202,226,206),81);
        draw(river,RGB(237,241,225),63);
        draw(river,water,54);
    }

    // 线路和车辆仍取自业务层的有向道路。此处的底色只表达道路走向。
    for (const auto& s : network_) draw(s.points,RGB(221,226,228),14);
    for (const auto& s : network_) draw(s.points,white,12);
}

} // namespace smarttransit::desktop
