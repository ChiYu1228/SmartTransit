#pragma once

#include "Canvas.h"
#include <map>

namespace smarttransit::desktop {

struct MapSegment {
    Path points;
    std::string number;   // 空路号表示步行
    double offset = 0;    // 总览中共线的线路并排显示
};

struct MapStop {
    StationId id;
    Point point;
    bool open;
    bool transfer = false;
    bool walking = false;
};

struct MapRoute {
    std::vector<MapSegment> segments;
    std::vector<MapStop> stops;
    bool journey = false;
};

// 点的坐标只用于绘图。图搜索、路程与时刻表不依赖示意图的几何形状。
class CityMap {
public:
    void rebuild(ISmartTransit& app, const std::vector<StationInfo>& stations,
                 const std::vector<LineInfo>& lines, const std::string& file);
    MapRoute journey(const Journey& plan) const;
    MapRoute route(const RouteProfile& profile, const std::string& number) const;
    void draw(Canvas& c, const CRect& rect, const MapRoute& route, double reveal,
              const TripPosition* vehicle, bool wholeNetwork, int firstAction, const LineInfo* preview);
    CString nodeLabel(StationNodeId node,StationId current) const;
    void fit(const MapRoute& route);
    void zoomBy(double factor, CPoint mouse);
    void centerOn(StationNodeId id);
    bool advance(ULONGLONG tick);
    bool zoomed() const { return view_.zoom > 1.; }
    void move(double dx, double dy);
    void glide(double dx, double dy);
    CRect bounds{0,0,0,0}; // 像素坐标，用于拖动和滚轮
    std::string city;

private:
    std::vector<StationInfo> stations_;
    std::map<StationId,Point> stationsXY_;
    std::map<StationNodeId,Point> nodesXY_;
    std::map<StationId,std::vector<MapStop>> platforms_;
    std::map<StationNodeId,StationId> parent_;
    std::map<StationNodeId,std::string> nodeNames_;
    std::map<RoadSegmentId,Path> roads_;
    std::map<LineStopId,RoadPath> outgoing_;
    std::vector<MapSegment> network_; // 一个共线路段最多画一次同一路号
    CBitmap base_, still_;
    std::vector<HitArea> stillHits_;
    // 平移量使用示意图的单位。窗口缩放时，视野中心保持不变。
    struct View { double zoom = 1; Point pan{}; };
    View view_, start_, target_;
    ULONGLONG since_ = 0;
    double ratio_ = 1, pixelRatio_ = 1;
    void aim(View next);
    static void limit(View& view);
    double unit_ = 1;
    Point origin_{};
    Point project(Point p) const;
    Path project(const Path& path) const;
    void drawNetwork(Canvas& c,const std::string& highlight);
    void drawSegments(Canvas& c,const std::vector<MapSegment>& segments,double reveal);
    void drawCar(Canvas& c,const std::vector<MapSegment>& segments,const TripPosition& car);
    void drawStations(Canvas& c,const CRect& area,const MapRoute& selected,double reveal,
                      bool wholeNetwork,int firstAction,const LineInfo* preview);
    void streets(Canvas& c);
    void paintBase(Canvas& c);
};

} // namespace smarttransit::desktop
