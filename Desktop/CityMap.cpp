#include "CityMap.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <utility>

namespace smarttransit::desktop {
namespace {

// 演示线网没有经纬度，给各站安排一组稳定的示意坐标。新站从剩余格子中选空位。
const std::map<std::string,Point> sample = {
    {"大学城",{134,426}}, {"人民广场",{447,295}}, {"博物馆",{662,387}},
    {"图书馆",{871,231}}, {"体育馆",{151,152}}, {"湖滨公园",{386,90}},
    {"火车站",{690,146}}, {"市医院",{882,65}}
};

double length(Point a, Point b) { return std::hypot(b.x-a.x,b.y-a.y); }

Point towards(Point a, Point b, double t)
{
    return {a.x + (b.x-a.x)*t, a.y + (b.y-a.y)*t};
}

// 每个转角用一小段二次贝塞尔曲线过渡，车辆与线路使用同一条折线。
Path rounded(const Path& path)
{
    Path result{path.front()};
    for (std::size_t i=1; i+1<path.size(); ++i) {
        auto a = path[i-1], b = path[i], c = path[i+1];
        double left = length(a,b), right = length(b,c);
        double r = std::min({26., left*.45, right*.45});
        if (r < .1) continue;
        auto start = towards(b,a,r/left), end = towards(b,c,r/right);
        for (int j=0; j<=6; ++j) {
            double t = j / 6.;
            result.push_back(towards(towards(start,b,t),towards(b,end,t),t));
        }
    }
    result.push_back(path.back());
    return result;
}

// 演示街区的弯道对应物理道路，同一段路上不同线路共用形状。
Path roadShape(Point a, Point b, const std::string& from, const std::string& to)
{
    if (a.x>b.x || (a.x==b.x && a.y>b.y)) {
        auto path = roadShape(b,a,to,from);
        std::reverse(path.begin(),path.end());
        return path;
    }
    Path bends;
    if (from == "大学城" && to == "人民广场")
        bends = b.y < 295 ? Path{{216,426},{216,345},{288,273}} :
                            Path{{282,426},{395,313}};
    else if (from == "人民广场" && to == "博物馆") bends = {{530,273},{644,387}};
    else if (from == "人民广场" && to == "图书馆") bends = {{645,304},{718,231}};
    else if (from == "博物馆" && to == "图书馆") bends = {{772,387},{871,288}};
    else if (from == "大学城" && to == "图书馆") bends = {{199,491},{827,491},{936,382},{936,296}};
    else if (from == "大学城" && to == "体育馆") bends = {{80,372},{80,178},{106,152}};
    else if (from == "体育馆" && to == "湖滨公园") bends = {{237,152},{299,90}};
    else if (from == "湖滨公园" && to == "火车站") bends = {{519,90},{575,146}};
    else if (from == "大学城" && to == "火车站") bends = {{134,320},{251,203},{633,203}};
    else if (from == "图书馆" && to == "市医院") bends = {{935,167},{935,118}};
    else if (from == "火车站" && to == "市医院") bends = {{765,146},{846,65}};
    else if (std::abs(b.x-a.x)>32 && std::abs(b.y-a.y)>32) {
        // 斜向街道尽量顺着连线绘制，避免相邻站之间连续两次直角转弯。
        double slope=std::abs((b.y-a.y)/(b.x-a.x));
        if (slope>.55 && slope<1.65) return {a,b};
        double mid = (a.x+b.x)*.5;
        bends = {{mid,a.y},{mid,b.y}};
    } else if (length(a,b)<1) {
        bends = {{a.x+44,a.y-38},{a.x+72,a.y},{a.x+38,a.y+36}};
    }
    bends.insert(bends.begin(),a);
    bends.push_back(b);
    return rounded(bends);
}

Point nextPosition(const std::map<StationId,Point>& used)
{
    Point best{500,295};
    double space = -1;
    for (int y=70; y<550; y+=40) {
        for (int x=92; x<920; x+=46) {
            Point p{double(x),double(y)};
            double nearest = 1000;
            for (auto& other : used) nearest = std::min(nearest,length(other.second,p));
            double score = nearest - length(p,{500,295})*.15;
            if (score > space) { best=p; space=score; }
        }
    }
    return best;
}

} // namespace

void CityMap::rebuild(ISmartTransit& app, const std::vector<StationInfo>& stations,
                      const std::vector<LineInfo>& lines, const std::string& file)
{
    stations_ = stations;
    stationsXY_.clear();
    nodesXY_.clear();
    platforms_.clear();
    parent_.clear();
    nodeNames_.clear();
    outgoing_.clear();
    roads_.clear();
    network_.clear();
    std::set<StationNodeId> served;
    for (const auto& info : lines) for (const auto& pattern : info.patterns)
        for (const auto& s : pattern.stops) served.insert(s.nodeId);
    std::map<StationNodeId,std::string> names;
    // 可选的 .map 只保存城市名和站点位置，缺少坐标时仍能查看线路。
    city.clear();
    if (!file.empty()) {
        std::ifstream input(std::filesystem::u8path(file + ".map"));
        std::string title, name;
        StationId id;
        Point p{};
        std::getline(input,title);
        while (input >> id.value >> p.x >> p.y >> name) {
            for (const auto& s : stations_) {
                if (s.id == id && s.name == name && p.x>=0 && p.x<=1000 && p.y>=0 && p.y<=560) {
                    stationsXY_[id] = p;
                    city = title;
                }
            }
        }
    }
    std::map<std::string,bool> placed;
    for (const auto& s : stations_) {
        auto it=sample.find(s.name);
        if (!stationsXY_.count(s.id) && it != sample.end() && !placed[s.name]) {
            stationsXY_[s.id] = it->second;
            placed[s.name] = true;
        }
    }
    for (const auto& s : stations_) {
        if (!stationsXY_.count(s.id)) stationsXY_[s.id] = nextPosition(stationsXY_);
        const auto nodes = ui::take(app.nodesAt(s.id));
        int count = 0, index = 0;
        for (const auto& node : nodes) if (served.count(node.id)) ++count;
        for (const auto& node : nodes) {
            Point p = stationsXY_.at(s.id);
            if (served.count(node.id) && count>1)
                p.y += ((count-1)*.5-index++) * std::min(22.,48./(count-1));
            if (node.kind==NodeKind::EntranceExit) p.x+=18;
            if (s.name=="人民广场") {
                if (node.name=="南站台") p={419,313};
                if (node.name=="北站台") p={447,273};
                if (node.name=="东站台") p={490,304};
            }
            if (served.count(node.id)) platforms_[s.id].push_back({s.id,p,node.open});
            parent_[node.id]=s.id;
            nodeNames_[node.id]=node.name;
            nodesXY_[node.id]=p;
            names[node.id]=s.name;
        }
    }
    // 撤站后可能有无所属站的道路途经点，仍然保留其路段。
    auto roads = ui::take(app.roads());
    using Ends = std::pair<StationNodeId,StationNodeId>;
    std::map<RoadSegmentId,Ends> ends;
    for (const auto& road : roads) {
        auto a=road.segment.from, b=road.segment.to;
        ends[road.id]={a,b};
        if (!nodesXY_.count(a) || !nodesXY_.count(b)) continue;
        roads_[road.id]=roadShape(nodesXY_.at(a),nodesXY_.at(b),names[a],names[b]);
    }
    // 总览里往返同一段只画一遍。选中线路和车辆依旧使用有向道路。
    std::map<Ends,std::map<std::string,Path>> corridors;
    for (const auto& info : lines) {
        for (const auto& pattern : info.patterns) {
            for (std::size_t i=0; i<pattern.stops.size(); ++i) {
                const auto& stop=pattern.stops[i];
                const auto& ids=stop.outgoing.roads;
                outgoing_[stop.id]=ids;
                Point a=nodesXY_.at(stop.nodeId);
                auto b=nodesXY_.at(pattern.stops[(i+1)%pattern.stops.size()].nodeId);
                for (std::size_t j=0; j<ids.size(); ++j) {
                    if (!roads_.count(ids[j])) {
                        double n=double(ids.size());
                        roads_[ids[j]]={towards(a,b,j/n), towards(a,b,(j+1)/n)};
                    }
                    auto pair=ends.at(ids[j]);
                    auto path=roads_.at(ids[j]);
                    if (pair.second<pair.first) {
                        std::swap(pair.first,pair.second);
                        std::reverse(path.begin(),path.end());
                    }
                    corridors[pair][info.line.number]=path;
                }
            }
        }
    }
    for (const auto& group : corridors) {
        double lane=-(group.second.size()-1.)*.5;
        for (const auto& item : group.second) {
            network_.push_back({item.second,item.first,lane});
            lane+=1.;
        }
    }
    view_=start_=target_={};
    since_=0;
    base_.DeleteObject();
    still_.DeleteObject();
}

MapRoute CityMap::journey(const Journey& plan) const
{
    MapRoute result;
    result.journey = true;
    for (const auto& leg : plan.legs) {
        for (std::size_t i=0; i<leg.points.size(); ++i) {
            const auto& p=leg.points[i];
            auto location=nodesXY_.at(p.nodeId);
            if (i==0 && !result.stops.empty()) {
                result.stops.back().transfer=true;
                result.stops.back().walking=leg.kind==LegKind::Walk;
            }
            else result.stops.push_back({p.stationId,location,p.open});
            if (i+1==leg.points.size()) break;
            if (leg.kind == LegKind::Walk) {
                result.segments.push_back({{location,nodesXY_.at(leg.points[i+1].nodeId)},{}});
            } else {
                for (auto road : outgoing_.at(p.stopId)) result.segments.push_back({roads_.at(road),leg.name});
            }
        }
    }
    return result;
}

MapRoute CityMap::route(const RouteProfile& profile, const std::string& number) const
{
    MapRoute result;
    for (const auto& p : profile.points) {
        if (p.roadId.isValid()) result.segments.push_back({roads_.at(p.roadId),number});
        if (p.stopId.isValid()) result.stops.push_back({parent_.at(p.nodeId),nodesXY_.at(p.nodeId),p.open});
    }
    return result;
}

CString CityMap::nodeLabel(StationNodeId node,StationId current) const
{
    auto owner=parent_.at(node);
    if (owner!=current) for (const auto& station:stations_) {
        if (station.id==owner) return wide(station.name+" · "+nodeNames_.at(node));
    }
    return wide(nodeNames_.at(node));
}

void CityMap::limit(View& v)
{
    const double extra=v.zoom-1;
    v.pan.x=std::clamp(v.pan.x,-500*extra,500*extra);
    v.pan.y=std::clamp(v.pan.y,-280*extra,280*extra);
}

void CityMap::aim(View next)
{
    still_.DeleteObject();
    limit(next);
    start_=view_;
    target_=next;
    since_=GetTickCount64();
}

// 按完整道路的包围盒取景。留白用于起终点、站名和右侧控件。
void CityMap::fit(const MapRoute& route)
{
    if (route.segments.empty()) { aim({}); return; }
    Point lo{1000,560}, hi{};
    for (const auto& s : route.segments) for (auto p : s.points) {
        lo.x=std::min(lo.x,p.x); lo.y=std::min(lo.y,p.y);
        hi.x=std::max(hi.x,p.x); hi.y=std::max(hi.y,p.y);
    }
    double z=std::clamp(std::min(766./(hi.x-lo.x+1),390./(hi.y-lo.y+1)),1.,2.45);
    aim({z,{(500-(lo.x+hi.x)*.5)*z,(279-(lo.y+hi.y)*.5)*z}});
}

void CityMap::centerOn(StationNodeId id)
{
    auto point=nodesXY_.at(id);
    double z=std::max(1.6,view_.zoom);
    aim({z,{(500-point.x)*z,(279-point.y)*z}});
}

void CityMap::zoomBy(double factor,CPoint mouse)
{
    // 从屏幕反算光标下的图上位置。连续滚动累加目标倍率，以当前帧为起点。
    double z=std::clamp(target_.zoom*factor,1.,3.5);
    double x=(mouse.x-bounds.CenterPoint().x)/pixelRatio_;
    double y=(mouse.y-bounds.CenterPoint().y)/pixelRatio_;
    aim({z,{x+(view_.pan.x-x)*z/view_.zoom,y+(view_.pan.y-y)*z/view_.zoom}});
}

bool CityMap::advance(ULONGLONG tick)
{
    if (!since_) return false;
    double t=std::min(1.,(tick-since_)/260.);
    double f=1-(1-t)*(1-t)*(1-t);
    view_.zoom=start_.zoom+(target_.zoom-start_.zoom)*f;
    view_.pan=towards(start_.pan,target_.pan,f);
    if (t>=1.) { view_=target_; since_=0; }
    return since_!=0;
}

void CityMap::move(double dx, double dy)
{
    since_=0;
    still_.DeleteObject();
    view_.pan.x+=dx/ratio_;
    view_.pan.y+=dy/ratio_;
    limit(view_);
    target_=view_;
}

// 松手后按最后一小段的速度减速，仍受同一套地图边界约束。
void CityMap::glide(double dx,double dy)
{
    auto next=view_;
    next.pan.x+=dx/ratio_;
    next.pan.y+=dy/ratio_;
    aim(next);
}

Point CityMap::project(Point p) const
{
    return {origin_.x + p.x*unit_,origin_.y + p.y*unit_};
}

Path CityMap::project(const Path& path) const
{
    Path result;
    for (auto p : path) result.push_back(project(p));
    return result;
}

} // namespace smarttransit::desktop
