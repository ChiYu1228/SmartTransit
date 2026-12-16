#include "MainFrame.h"

#include <algorithm>

namespace smarttransit::desktop {
using ui::take;
using std::to_string;

void MainFrame::drawRoute(Canvas& c)
{
    if (lines_.empty() || !profile_.ok()) {
        c.text(34,135,680,50,L"还没有可显示的线路",22,ink,true);
        c.button(34,213,150,42,L"打开数据管理",Navigation+Manage,true);
        return;
    }
    const auto& path=current_.patterns[direction_];
    const auto& points=profile_.data->points;
    const auto& number=current_.line.number;
    const bool loop=path.direction!=RouteDirection::Outbound && path.direction!=RouteDirection::Inbound;
    const int y=c.h-169;
    const auto color=lineColor(number);
    TripPosition car;
    if (!trips_.empty()) {
        car=take(app_.tripPosition(trips_[trip_].id,clock_.now()));
        // 二分查找先定位到物理路段，再补上这一秒内的插值。
        if (car.pointIndex && *car.pointIndex+1<points.size() && car.state!=TripState::Waiting) {
            const auto i=*car.pointIndex;
            auto seconds=points[i+1].offsetSeconds-points[i].offsetSeconds;
            double extra=fraction_/(1000.*seconds);
            car.progress+=extra;
            car.distanceMeters+=extra*(points[i+1].distanceMeters-points[i].distanceMeters);
            if (car.progress>0) car.state=TripState::InTransit;
        }
    }
    drawMap(c,{side_,0,c.w,y},route_,trips_.empty()?nullptr:&car);
    if (trips_.empty() || car.state==TripState::Cancelled) {
        c.text(side_+40,y+44,c.w-side_-80,45,trips_.empty()?L"当天没有排班":L"本班车已取消",
               21,ink,true,DT_CENTER);
        if (trips_.size()>1) c.button((side_+c.w)/2-75,y+97,150,40,L"选择其他班次",SelectTrip);
        else c.button((side_+c.w)/2-75,y+97,150,40,L"查看运营时段",Schedule);
    } else drawPlayback(c,side_,y,car);

    if (!beginSide(c)) return;
    c.badge(26,98,106,number,43);
    c.chevron(151,120,ink);
    c.hit(21,91,151,55,SelectLine);
    c.text(193,98,143,43,wide(ui::directionText(path.direction)),17,c.hover==SelectPattern?blue:ink,true,DT_RIGHT);
    c.chevron(355,120);
    c.hit(193,91,181,55,SelectPattern);

    CString title=wide(path.stops.front().stationName);
    if (loop) title+=L" 环行";
    else title+=L" → "+wide(path.stops.back().stationName);
    c.text(26,151,350,41,title,20,ink,true);
    c.text(26,197,347,30,wide(to_string(path.stops.size())+" 站    ")+metersText(path.distanceMeters)+
           L"    "+durationText(path.baseTravelSeconds),16,soft);
    c.stroke(26,245,371,245,line);
    c.text(26,257,114,41,L"发车班次",15,soft);
    if (!trips_.empty()) {
        const auto& t=trips_[trip_];
        CString info=timeLabel(t.trip.departureSeconds);
        if (!t.departure) info+=L"   已取消";
        else if (t.record && t.record->record.delaySeconds) info+=L"   实发 "+timeLabel(*t.departure);
        else info+=wide("    #"+to_string(t.id.value));
        c.text(108,257,225,41,info,16,c.hover==SelectTrip?blue:ink,true,DT_RIGHT);
        c.chevron(355,278);
        c.hit(16,247,357,58,SelectTrip);
    } else c.text(140,257,225,41,L"暂无排班",16,soft,false,DT_RIGHT);
    c.box(0,306,pane,7,paper);
    drawStops(c,trips_.empty()?nullptr:&car);

    c.stroke(25,c.h-68,pane-25,c.h-68,line);
    c.text(26,c.h-62,215,55,L"线路与运营时段",16,blue,true);
    c.chevron(358,c.h-35,blue,true);
    c.hit(20,c.h-64,pane-40,60,Schedule);
}

void MainFrame::drawStops(Canvas& c,const TripPosition* car)
{
    const auto& points=profile_.data->points;
    const auto color=lineColor(current_.line.number);
    std::vector<std::size_t> stops;
    int current=0;
    for (std::size_t i=0;i<points.size();++i) {
        if (!points[i].stopId.isValid()) continue;
        if (car && car->pointIndex && i<=*car->pointIndex) current=static_cast<int>(stops.size());
        stops.push_back(i);
    }
    int count=static_cast<int>(stops.size());
    int top=332;
    int height=c.h-top-78;
    stopCount_=std::max(2,height/52);
    if (count>stopCount_) {
        top+=40;
        height-=40;
        stopCount_=height/52;
        bool outside=current<firstStop_ || current+1>=firstStop_+stopCount_;
        if (followStop_ || (running_ && current!=previousStop_ && outside)) firstStop_=current-1;
        firstStop_=std::clamp(firstStop_,0,count-stopCount_);
        c.text(26,321,138,36,L"沿途站点",15,soft);
        bool returns=stops.size()>current_.patterns[direction_].stops.size();
        CString range=wide(to_string(firstStop_+1)+" – "+to_string(firstStop_+stopCount_)+" 站");
        if (returns && firstStop_+stopCount_==count) range=L"含返回起点";
        c.text(146,321,128,36,range,14,soft,false,DT_RIGHT);
        if (firstStop_>0) c.button(291,321,36,35,L"↑",EarlierStops);
        if (firstStop_+stopCount_<count) c.button(336,321,36,35,L"↓",LaterStops);
    } else firstStop_=0;
    previousStop_=current;
    followStop_=false;
    int step=std::min(67,height/std::max(1,std::min(count,stopCount_)));
    double row=scrollPosition(firstStop_);
    int first=int(row), last=std::min(count,int(std::ceil(row))+stopCount_);
    int saved=c.dc.SaveDC();
    c.dc.IntersectClipRect(c.screenX(0),c.px(top),c.screenX(pane),c.px(top+step*stopCount_));
    // 快线经过一个非停靠点时，左侧仍处于相邻两站之间。
    const bool passing=car && car->state==TripState::Passing && car->pointIndex &&
                       !points[*car->pointIndex].stopId.isValid();
    const bool moving=passing || (car && car->state==TripState::InTransit);
    const bool departed=car && car->pointIndex && car->state!=TripState::Waiting;
    // 左侧按停靠时间插值，遇到快线经过的道路节点时不多画一个站。
    double progress=0;
    if (moving && current+1<count) {
        auto offset=points[stops[current]].offsetSeconds;
        auto interval=points[stops[current+1]].offsetSeconds-offset;
        auto elapsed=clock_.now()-*trips_[trip_].departure;
        progress=std::clamp((elapsed+fraction_/1000.-offset)/interval,0.,1.);
    }
    for (int i=first;i<last;++i) {
        int y=top+pixel((i-row)*step);
        bool here=departed && current==i && !moving;
        bool next=moving && car->nextStop && car->nextStop->stopId==points[stops[i]].stopId;
        if (c.hover==Stop+i) c.box(16,y,365,step,paper,6);
        const auto& p=points[stops[i]];
        int cy=y+step/2;
        if (i+1<last) {
            c.stroke(39,cy,39,cy+step,departed && i<current?color:RGB(201,214,224),3);
            if (moving && current==i) c.stroke(39,cy,39,cy+step*progress,color,3);
        }
        if (here) c.dot(39,cy,13,ice);
        c.dot(39,cy,here?9:6.4,p.open?color:red);
        c.dot(39,cy,3.3,white);
        auto name=wide(p.name);
        if (i>=int(current_.patterns[direction_].stops.size())) name+=L" · 终";
        c.text(66,y,167,step,name,17,here || next?color:ink,here || next);
        if (!p.open) c.text(216,y,150,step,L"通过不停",15,red,false,DT_RIGHT);
        else if (car && trips_[trip_].departure) {
            auto arrival=*trips_[trip_].departure+p.offsetSeconds;
            CString eta=timeLabel(arrival);
            if (arrival/86400>day_-1) eta=L"次日 "+eta;
            c.text(225,y,141,step,eta,16,here || next?color:soft,here || next,DT_RIGHT);
        } else if (i) c.text(215,y,151,step,durationText(p.offsetSeconds),15,soft,false,DT_RIGHT);
        if (car && trips_[trip_].departure && y>=top && y+step<=top+step*stopCount_) c.hit(16,y,365,step,Stop+i);
    }
    if (moving && current>=first && current+1<last) {
        double y=top+step/2+step*(current-row+progress);
        c.dot(39,y,9,white);
        c.dot(39,y,6.5,color);
    }
    c.dc.RestoreDC(saved);
}

void MainFrame::drawPlayback(Canvas& c,int x,int y,const TripPosition& car)
{
    const auto& t=trips_[trip_];
    auto bus=take(app_.getVehicle(t.trip.vehicleId));
    int w=c.w-x;
    double part=std::clamp((clock_.now()-*t.departure+fraction_/1000.)/(*t.arrival-*t.departure),0.,1.);
    CString status;
    switch (car.state) {
    case TripState::Waiting: status=L"等待发车"; break;
    case TripState::Finished: status=L"已到终点"; break;
    case TripState::AtStop: status=L"停靠  "+wide(profile_.data->points[*car.pointIndex].name); break;
    case TripState::Passing: status=L"通过  "+wide(profile_.data->points[*car.pointIndex].name); break;
    default: status=running_?L"行驶中":L"已暂停"; break;
    }
    if (car.nextStop) {
        CString next=L"下一站  "+wide(car.nextStop->stationName)+L"   "+timeLabel(car.nextStop->time);
        if (car.state==TripState::InTransit) {
            auto left=car.nextStop->time-clock_.now();
            status=running_?next:L"已暂停    "+next;
            if (running_) status+=L"    还有 "+durationText(left);
        } else status+=L"    "+next;
    }
    int space=w<850?243:284;
    c.text(x+29,y+12,w-space-45,42,status,18,ink,true);
    CString info=wide(bus.fleetNumber+"    ")+metersText(std::llround(car.distanceMeters));
    if (w>=850) info+=L" / "+metersText(current_.patterns[direction_].distanceMeters);
    c.text(c.w-space,y+14,space-30,38,info,15,soft,false,DT_RIGHT);

    int left=x+94, right=c.w-94, trackY=y+76;
    auto color=lineColor(current_.line.number);
    c.text(x+24,trackY-17,64,34,timeLabel(*t.departure),14,soft);
    c.text(right+6,trackY-17,64,34,timeLabel(*t.arrival),14,soft,false,DT_RIGHT);
    c.stroke(left,trackY,right,trackY,line,5);
    const double position=left+part*(right-left);
    if (part>0) c.stroke(left,trackY,position,trackY,color,5);
    for (const auto& p : profile_.data->points) {
        if (!p.stopId.isValid()) continue;
        double px=left+(right-left)*(double(p.offsetSeconds)/current_.patterns[direction_].baseTravelSeconds);
        c.dot(px,trackY,4.4,px<=position?color:RGB(169,180,193));
    }
    c.dot(position,trackY,c.hover==Scrub || pressed_==Scrub?10:8,color);
    c.dot(position,trackY,4,white);
    track_.SetRect(c.screenX(left),c.px(trackY-17),c.screenX(right),c.px(trackY+17));
    c.hit(left-8,trackY-17,right-left+16,34,Scrub);

    int cy=y+128, cx=x+54;
    c.dot(cx,cy,c.pressed==Play?22:24,c.hover==Play?ink:blue);
    if (running_) {
        c.box(cx-7,cy-8,5,16,white,1);
        c.box(cx+2,cy-8,5,16,white,1);
    } else c.polygon({{cx-5.,cy-10.},{cx+11.,cy+0.},{cx-5.,cy+10.}},white);
    c.hit(cx-25,cy-25,50,50,Play);
    auto stamp=ui::timeText(clock_.now());
    c.text(x+98,cy-21,162,42,wide(stamp.substr(stamp.size()-8)),23,ink,true);
    c.button(x+272,cy-19,106,38,wide(to_string(speed_)+" 倍速"),Speed);
    c.button(c.w-271,cy-19,111,38,L"跳转时刻",Seek);
    c.button(c.w-148,cy-19,118,38,simulating_?L"结束模拟":L"回到起点",End);
}

} // namespace smarttransit::desktop
