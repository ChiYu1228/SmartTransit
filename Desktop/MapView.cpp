#include "CityMap.h"

#include <algorithm>
#include <cmath>

namespace smarttransit::desktop {
namespace {

double distance(Point a, Point b)
{
    return std::hypot(b.x-a.x,b.y-a.y);
}

double pathLength(const Path& path)
{
    double result=0;
    for (std::size_t i=1; i<path.size(); ++i) result+=distance(path[i-1],path[i]);
    return result;
}

// 对折线按长度插值。即使道路有拐弯，车也沿已经画出的路走。
Point along(const Path& points, double part, Point* forward=nullptr, Path* prefix=nullptr)
{
    double total=pathLength(points);
    double remain=total*std::clamp(part,0.,1.);
    if (prefix) prefix->push_back(points.front());
    for (std::size_t i=1; i<points.size(); ++i) {
        auto a=points[i-1], b=points[i];
        double len=distance(a,b);
        if (len<.001) continue;
        if (remain<=len+.001) {
            Point dir{(b.x-a.x)/len,(b.y-a.y)/len};
            Point p{a.x+dir.x*remain,a.y+dir.y*remain};
            if (forward) *forward=dir;
            if (prefix) prefix->push_back(p);
            return p;
        }
        if (prefix) prefix->push_back(b);
        remain-=len;
    }
    return points.back();
}

void directionMark(Canvas& c, const Path& path)
{
    if (distance(path.front(),path.back())<70) return;
    Point d{};
    auto p=along(path,.65,&d);
    c.path({{p.x-3*d.x-3*d.y,p.y-3*d.y+3*d.x},
            {p.x+2*d.x,p.y+2*d.y},
            {p.x-3*d.x+3*d.y,p.y-3*d.y-3*d.x}},white,1.9);
}

void drawVehicle(Canvas& c, Point p, Point d)
{
    // 车头始终正立，三角指针指向实际的行驶方向。
    const COLORREF color=RGB(20,51,95);
    c.dot(p.x,p.y+1,22,RGB(174,190,204));
    c.dot(p.x,p.y,22,white);
    c.polygon({{p.x+14*d.x-9*d.y,p.y+14*d.y+9*d.x},
               {p.x+30*d.x,p.y+30*d.y},
               {p.x+14*d.x+9*d.y,p.y+14*d.y-9*d.x}},color);
    c.dot(p.x,p.y,18,color);
    c.dot(p.x,p.y,15,white);
    c.bus(p.x,p.y,24,color);
}

void label(Canvas& c, int x, int y, const CString& title, bool selected, bool hot)
{
    // 文字描边让站名在路网和河面上都清晰。
    const int size=selected?17:15;
    for (int dx : {-1,1}) for (int dy : {-1,1})
        c.text(x-67+dx,y+dy,134,26,title,size,white,true,DT_CENTER);
    c.text(x-67,y,134,26,title,size,hot?blue:selected?ink:RGB(62,77,99),selected,DT_CENTER);
}

void pin(Canvas& c, int x, int y, const CString& name, const CString& sign, COLORREF color)
{
    int w=std::min(172,48+17*name.GetLength()), left=x-w/2;
    c.box(left,y+2,w,36,RGB(190,198,201),7);
    c.box(left,y,w,36,white,7);
    c.box(left+5,y+5,26,26,color,5);
    c.text(left+5,y+5,26,26,sign,15,white,true,DT_CENTER);
    c.text(left+37,y,w-43,36,name,17,ink,true,DT_CENTER);
}

} // namespace

void CityMap::draw(Canvas& c, const CRect& area, const MapRoute& selected, double reveal,
                   const TripPosition* car, bool wholeNetwork, int firstAction, const LineInfo* preview)
{
    CRect previous=bounds;
    bounds.SetRect(c.screenX(area.left),c.px(area.top),c.screenX(area.right),c.px(area.bottom));
    int saved=c.dc.SaveDC();
    c.dc.IntersectClipRect(&bounds);
    ratio_=std::min((area.Width()-20)/1000.,(area.Height()-12)/569.);
    pixelRatio_=ratio_*c.scale;
    // 车辆播放时只移动车标。地图没动就复用上一张空车线路图和它的点击区域。
    bool stable=car && !since_ && reveal>=1 && previous==bounds && c.hover<firstAction;
    if (!stable) still_.DeleteObject();
    bool reuse=still_.GetSafeHandle()!=nullptr;
    auto firstHit=c.hits.size();
    if (!reuse) paintBase(c);
    unit_=ratio_*view_.zoom;
    origin_={area.CenterPoint().x-500*unit_+view_.pan.x*ratio_,
             area.CenterPoint().y-279*unit_+view_.pan.y*ratio_};
    if (!reuse) {
        if (wholeNetwork) drawNetwork(c,preview?preview->line.number:"");
        drawSegments(c,selected.segments,reveal);
        drawStations(c,area,selected,reveal,wholeNetwork,firstAction,preview);
    }
    if (stable) {
        CDC layer;
        layer.CreateCompatibleDC(&c.dc);
        if (!reuse) still_.CreateCompatibleBitmap(&c.dc,bounds.Width(),bounds.Height());
        auto* old=layer.SelectObject(&still_);
        if (reuse) {
            c.dc.BitBlt(bounds.left,bounds.top,bounds.Width(),bounds.Height(),&layer,0,0,SRCCOPY);
            c.hits.insert(c.hits.end(),stillHits_.begin(),stillHits_.end());
        } else {
            layer.BitBlt(0,0,bounds.Width(),bounds.Height(),&c.dc,bounds.left,bounds.top,SRCCOPY);
            stillHits_.assign(c.hits.begin()+firstHit,c.hits.end());
        }
        layer.SelectObject(old);
    }
    if (car && car->pointIndex && !selected.segments.empty()) drawCar(c,selected.segments,*car);
    c.dc.RestoreDC(saved);
}

void CityMap::drawNetwork(Canvas& c,const std::string& highlight)
{
    for (const auto& s : network_) {
        auto path=project(s.points);
        if (!highlight.empty()) { c.path(path,RGB(187,201,214),3.8); continue; }
        // 对共线路段做屏幕上的平行偏移，不改动行车坐标。
        if (s.offset!=0) {
            auto a=path.front(), b=path.back();
            double shift=4.5*s.offset/std::max(1.,distance(a,b));
            for (auto& p : path) { p.x-=(b.y-a.y)*shift; p.y+=(b.x-a.x)*shift; }
        }
        c.path(path,lineColor(s.number),4.1);
    }
    if (!highlight.empty()) {
        for (const auto& s : network_) if (s.number==highlight) c.path(project(s.points),white,11);
        for (const auto& s : network_) if (s.number==highlight) c.path(project(s.points),lineColor(s.number),7);
    }
}

void CityMap::drawSegments(Canvas& c,const std::vector<MapSegment>& segments,double reveal)
{
    // 展开动画按图上长度前进，经过很短的换乘通道时不会停顿。
    double remaining=0;
    // 先统一铺白边，避免后一个道路段盖住前一段的接缝。
    for (const auto& s : segments) {
        remaining+=pathLength(s.points)*reveal;
        c.path(project(s.points),white,s.number.empty()?8:13);
    }
    for (const auto& s : segments) {
        const auto path=project(s.points);
        bool walk=s.number.empty();
        if (reveal<1) c.path(path,RGB(175,191,209),walk?4:8,walk);
        double length=pathLength(s.points);
        double part=std::clamp(remaining/std::max(.001,length),0.,1.);
        remaining-=length;
        auto color=walk?ink:lineColor(s.number);
        Path shown;
        if (part<1) along(path,part,nullptr,&shown);
        else shown=path;
        if (part>0) c.path(shown,color,walk?4:8,walk);
        if (!walk && part>.98) directionMark(c,path);
    }
}

void CityMap::drawCar(Canvas& c,const std::vector<MapSegment>& segments,const TripPosition& car)
{
    auto index=*car.pointIndex;
    auto i=std::min(index,segments.size()-1);
    auto path=project(segments[i].points);
    double progress=i==index?car.progress:1.;
    Point forward{};
    auto vehicle=along(path,progress,&forward);
    // 用前后两个位置的连线平滑车头转向，拐角处也考虑相邻路段。
    auto before=progress<.06 && i ? along(project(segments[i-1].points),.94+progress) : along(path,progress-.06);
    auto after=progress>.94 && i+1<segments.size() ? along(project(segments[i+1].points),progress-.94) : along(path,progress+.06);
    double len=distance(before,after);
    if (len>.01) forward={(after.x-before.x)/len,(after.y-before.y)/len};
    if (car.state==TripState::Finished) forward={};
    drawVehicle(c,vehicle,forward);
}

void CityMap::drawStations(Canvas& c,const CRect& area,const MapRoute& selected,double reveal,
                           bool wholeNetwork,int firstAction,const LineInfo* preview)
{
    const auto& segments=selected.segments;
    std::string highlight=preview?preview->line.number:"";
    std::map<StationId,MapStop> active;
    if (preview) {
        for (const auto& pattern : preview->patterns) for (const auto& stop : pattern.stops)
            active[stop.stationId]={stop.stationId,nodesXY_.at(stop.nodeId),stop.open};
    }
    for (const auto& s : selected.stops) {
        if (!active.count(s.id) || s.transfer) active[s.id]=s;
        Point p=project(s.point);
        c.dot(p.x,p.y,8.5,white);
        c.dot(p.x,p.y,7,s.open?ink:red);
        c.dot(p.x,p.y,4.4,white);
        if (!s.open) c.stroke(p.x-5,p.y+5,p.x+5,p.y-5,red,2);
    }

    // 先给控件和全部站点留位，再按换乘、沿途、其他站的顺序放置站名。
    std::vector<CRect> used;
    used.emplace_back(area.right-142,area.top,area.right,area.top+66);
    used.emplace_back(area.right-70,area.bottom-156,area.right,area.bottom);
    used.emplace_back(area.left,area.bottom-36,area.left+164,area.bottom);
    auto freeSpace=[&](const CRect& rect) {
        if (rect.top<area.top+2 || rect.bottom>area.bottom-2 ||
            rect.left<area.left+2 || rect.right>area.right-2) return false;
        CRect cross;
        for (const auto& box : used) if (cross.IntersectRect(&rect,&box)) return false;
        return true;
    };
    // 沿可见线路取样，给站名选一个遮挡较少的位置。
    std::vector<CPoint> trace;
    for (const auto& s : wholeNetwork?network_:segments) {
        auto path=project(s.points);
        for (std::size_t i=1;i<path.size();++i) {
            auto a=path[i-1], b=path[i];
            int count=1+int(distance(a,b)/9);
            for (int j=0;j<count;++j)
                trace.emplace_back(pixel(a.x+(b.x-a.x)*j/count),pixel(a.y+(b.y-a.y)*j/count));
        }
    }
    for (int pass=0; pass<=3; ++pass) {
        for (std::size_t i=0;i<stations_.size();++i) {
            const auto& s=stations_[i];
            const auto it=active.find(s.id);
            bool chosen=it!=active.end();
            bool start=chosen && selected.journey && selected.stops.front().id==s.id;
            bool end=chosen && selected.journey && selected.stops.back().id==s.id;
            bool transfer=chosen && it->second.transfer;
            bool flag=start || end || transfer;
            if (pass && pass!=(flag?1:chosen?2:3)) continue;
            Point p=project(chosen?it->second.point:stationsXY_.at(s.id));
            int x=pixel(p.x), y=pixel(p.y);
            if (!area.PtInRect({x,y})) continue;
            int action=firstAction+static_cast<int>(i);
            bool hot=c.hover==action;
            bool other=!wholeNetwork && !chosen && !hot && !s.underMaintenance && !segments.empty();
            if (other) {
                // 快线通过的道路节点不画成停车点，放大后仍可指向站点查询。
                bool passing=false;
                for (auto a : trace) if (std::abs(a.x-x)<7 && std::abs(a.y-y)<7) { passing=true; break; }
                if (passing) {
                    if (!pass) c.hit(x-10,y-10,20,20,action);
                    continue;
                }
            }
            if (!pass) {
                if (wholeNetwork && platforms_.count(s.id)) {
                    // 总览把站台画在线路实际经过的位置，不能用站区中心替代。
                    auto color=chosen?lineColor(highlight):preview?RGB(157,170,187):ink;
                    for (const auto& platform : platforms_.at(s.id)) {
                        auto q=project(platform.point);
                        c.dot(q.x,q.y,chosen?7:6.2,platform.open?color:red);
                        c.dot(q.x,q.y,chosen?4.7:3.8,white);
                        if (!platform.open) c.stroke(q.x-4,q.y+4,q.x+4,q.y-4,red,2);
                        int qx=pixel(q.x), qy=pixel(q.y);
                        used.emplace_back(qx-8,qy-8,qx+8,qy+8);
                        c.hit(qx-11,qy-11,22,22,action);
                    }
                } else if (!chosen) {
                    c.dot(x,y,4.4,s.underMaintenance?red:RGB(136,150,163));
                    c.dot(x,y,2.6,white);
                    if (s.underMaintenance) c.stroke(x-4,y+4,x+4,y-4,red,2);
                }
                if (hot) { c.dot(x,y,10,blue); c.dot(x,y,6,white); }
                c.hit(x-12,y-12,24,24,action);
                used.emplace_back(x-10,y-10,x+10,y+10);
                continue;
            }
            if (other && stations_.size()>12 && view_.zoom<1.65) continue;
            auto name=wide(s.name);
            int w=flag?std::min(172,48+17*name.GetLength()):std::min(134,12+17*name.GetLength());
            int h=flag?36:26;
            int labelX=std::clamp<int>(x,area.left+w/2+5,area.right-w/2-5);
            int pad=chosen && !wholeNetwork && !selected.journey?23:14;
            if (wholeNetwork && platforms_.count(s.id) && platforms_.at(s.id).size()>1)
                pad+=pixel(11*unit_);
            int top=y-pad-h, bottom=y+pad;
            if (s.name=="博物馆" || s.name=="大学城" || s.name=="市医院") std::swap(top,bottom);
            CPoint places[]={{labelX,top},{labelX,bottom},{x-pad-w/2,y-h/2},{x+pad+w/2,y-h/2}};
            CRect best(0,0,0,0);
            int fewest=static_cast<int>(trace.size())+1;
            for (auto at : places) {
                CRect rect(at.x-w/2,at.y,at.x+w/2,at.y+h);
                if (!freeSpace(rect)) continue;
                int covered=0;
                for (auto point : trace) if (rect.PtInRect(point)) ++covered;
                if (covered<fewest) { best=rect; fewest=covered; }
                if (!covered) break;
            }
            if (best.IsRectEmpty()) continue;
            used.push_back(best);
            int cx=best.CenterPoint().x;
            if (flag) pin(c,cx,best.top,name,start?L"起":end?L"终":it->second.walking?L"步":L"换",start?green:end?red:blue);
            else {
                bool interchange=wholeNetwork && !preview && platforms_.count(s.id) && platforms_.at(s.id).size()>1;
                label(c,cx,best.top,name,chosen || interchange || hot,hot);
            }
            c.hit(best.left,best.top,best.Width(),best.Height(),action);
        }
    }

    // 线路标牌直接落在对应路线上，绕开站名、站点和缩放控件。
    if (selected.journey || wholeNetwork) {
        std::map<std::string,bool> marked;
        for (const auto& stop : selected.stops) {
            auto p=project(stop.point);
            used.emplace_back(pixel(p.x)-19,pixel(p.y)-19,pixel(p.x)+19,pixel(p.y)+19);
        }
        for (const auto& s : wholeNetwork?network_:segments) {
            if (s.number.empty() || marked[s.number] || reveal<.92) continue;
            if (!highlight.empty() && highlight!=s.number) continue;
            auto p=project(s.points);
            int width=std::min(86,25+13*wide(s.number).GetLength());
            if (pathLength(p)<width+(wholeNetwork && !preview?66:28)) continue;
            for (double pos : {.35,.5,.76,.24}) {
                auto at=along(p,pos);
                int x=pixel(at.x)-width/2, y=pixel(at.y)-12;
                CRect r(x-4,y-4,x+width+4,y+28);
                if (!freeSpace(r)) continue;
                c.box(x-2,y-2,width+4,28,white,5);
                c.badge(x,y,width,s.number,24);
                marked[s.number]=true;
                used.push_back(r);
                break;
            }
        }
    }
}

} // namespace smarttransit::desktop
