#include "MainFrame.h"

#include <algorithm>

namespace smarttransit::desktop {
namespace {

void location(Canvas& c, int y, bool start, const CString& name, int action)
{
    auto color=start?green:red;
    if (c.hover==action) c.box(27,y-23,282,46,white,10);
    c.dot(49,y,7,color);
    c.dot(49,y,3,white);
    c.text(70,y-21,226,42,name,19,ink,true);
    c.hit(23,y-26,292,52,action);
}

// 列表只保留比较方案所需的信息。选中后再查看沿途细节。
void option(Canvas& c,const Journey& plan,int y,int height,int action,int open,bool selected)
{
    int left=20, width=pane-left*2;
    bool hot=c.hover==action || c.hover==open;
    if (!selected && hot) c.box(left,y,width,height,paper,15);
    else if (!selected) c.stroke(left+14,y+height-1,pane-left-14,y+height-1,line);

    int x=37, top=y+(height-98)/2;
    c.text(x,top,202,35,durationText(plan.totalSeconds),23,selected?blue:ink,true);
    CString arrival=L"按线路估算";
    if (plan.arrival) {
        auto at=*plan.arrival;
        arrival=timeLabel(at)+L" 到达";
        if (at/86400>(at-plan.totalSeconds)/86400) arrival=L"次日 "+arrival;
    }
    c.text(210,top+1,131,34,arrival,15,soft,false,DT_RIGHT);
    c.chevron(354,top+18,hot||selected?blue:soft,true);
    bool walking=false;
    for (const auto& leg : plan.legs) {
        if (walking && leg.kind==LegKind::Walk) continue;
        walking=leg.kind==LegKind::Walk;
        int w=walking?42:std::clamp(20+15*wide(leg.name).GetLength(),54,94);
        if (x+w+(x==37?0:23)>354) { c.text(x,top+40,30,26,L"…",16,soft); break; }
        if (x!=37) { c.chevron(x+11,top+53,soft,true); x+=23; }
        if (walking) c.text(x,top+40,w,26,L"步行",15,ink,true,DT_CENTER);
        else c.badge(x,top+40,w,leg.name,26);
        x+=w;
    }
    if (plan.legs.empty()) c.text(x,top+40,292,26,L"已在目的地",15,green);
    CString summary;
    if (plan.transfers) summary=wide("换乘 "+std::to_string(plan.transfers)+" 次");
    else if (plan.rideSeconds) summary=plan.walkSeconds?L"无需换乘":L"直达";
    else summary=plan.walkSeconds?L"全程步行":L"无需乘车";
    if (plan.walkMeters) summary+=L"   步行 "+metersText(plan.walkMeters);
    else if (plan.transfers) summary+=L"   同站台";
    if (plan.waitSeconds) summary+=L"   候车 "+durationText(plan.waitSeconds);
    c.text(37,top+73,324,25,summary,14,soft);
    c.hit(left,y,width,height,action);
    c.hit(335,y,43,height,open);
}

} // namespace

void MainFrame::drawPlan(Canvas& c)
{
    if (panel_==ChooseFrom || panel_==ChooseTo) drawMap(c,{side_,0,c.w,c.h},{});
    else drawMap(c,{side_,0,c.w,c.h},itinerary_);
    if (!beginSide(c)) return;
    if (details_ && !plans_.empty()) { drawSteps(c,plans_[chosen_]); return; }

    c.box(21,76,356,116,paper,15);
    c.stroke(69,134,296,134,RGB(221,226,235));
    c.path({{49,109},{49,159}},RGB(158,172,191),1.8,true);
    location(c,106,true,stationLabel(query_.from),ChooseFrom);
    location(c,162,false,stationLabel(query_.to),ChooseTo);
    c.dot(340,134,22,c.hover==Swap?ice:white);
    c.path({{330,130},{335,125},{335,143}},blue,2);
    c.path({{350,138},{345,143},{345,125}},blue,2);
    c.hit(315,107,51,54,Swap);

    c.clock(37,224,scheduled_?blue:soft);
    c.text(58,203,126,42,scheduled_?timeLabel(seconds_)+L" 出发":CString(L"出发时间"),16,c.hover==Time?blue:ink);
    c.chevron(182,224);
    c.hit(21,199,180,50,Time);
    c.text(213,203,101,42,L"按班次",15,soft,false,DT_RIGHT);
    c.box(327,212,43,24,scheduled_?blue:RGB(169,180,195),12);
    c.dot(scheduled_?358:339,224,9,white);
    c.hit(231,199,149,50,ToggleSchedule);

    const wchar_t* priorities[]={L"综合推荐",L"时间优先",L"少换乘",L"少步行"};
    c.stroke(21,303,pane-21,303,line);
    for (int i=0;i<4;++i) {
        int x=17+91*i;
        bool on=static_cast<int>(query_.preference)==i;
        c.text(x,249,91,52,priorities[i],16,on || c.hover==Preference+i?blue:soft,on,DT_CENTER);
        c.hit(x,248,91,55,Preference+i);
    }
    double preference=oldPreference_+(int(query_.preference)-oldPreference_)*reveal_;
    c.box(42+pixel(91*preference),300,41,4,blue,2);
    if (plans_.empty()) {
        c.text(28,348,340,41,L"暂无可用路线",20,ink,true);
        c.text(28,397,347,30,stations_.empty()?L"请先添加站点和线路":L"试试其他时间，或关闭按班次查询",15,soft);
        return;
    }
    const auto start=chosen_/3*3;
    int row=std::min(165,(c.h-316-(plans_.size()>3?49:5))/3);
    int slot=int(chosen_%3);
    double selection=oldOption_+(slot-oldOption_)*reveal_;
    int top=316+pixel(row*selection);
    c.box(20,top,pane-40,row-8,RGB(111,161,251),15);
    c.box(21,top+1,pane-42,row-10,RGB(241,247,255),14);
    for (std::size_t i=start;i<std::min(start+3,plans_.size());++i) {
        int offset=static_cast<int>(i-start);
        option(c,plans_[i],316+row*offset,row-8,PickRoute+offset,OpenRoute+offset,i==chosen_);
    }
    if (plans_.size()>3) {
        if (start) c.button(26,c.h-44,88,34,L"上一页",Previous);
        c.text(134,c.h-44,130,34,wide(std::to_string(start/3+1)+" / "+std::to_string((plans_.size()+2)/3)),15,soft,false,DT_CENTER);
        if (start+3<plans_.size()) c.button(281,c.h-44,88,34,L"下一页",Next);
    }
}

void MainFrame::drawSteps(Canvas& c,const Journey& plan)
{
    c.button(22,20,98,38,L"返回方案",Back);
    c.text(145,18,225,42,L"完整站序",15,blue,true,DT_RIGHT);
    c.hit(262,14,116,51,More);
    c.text(27,82,346,43,stationLabel(query_.from)+L"  →  "+stationLabel(query_.to),21,ink,true);
    auto summary=durationText(plan.totalSeconds);
    if (plan.arrival) summary+=L"    "+timeLabel(*plan.arrival)+L" 到达";
    c.text(27,126,345,35,summary,16,soft);
    c.stroke(26,177,372,177,line);
    if (plan.legs.empty()) { c.text(27,215,330,40,L"已在目的地",18,green); return; }
    auto end=std::min(firstLeg_+4,plan.legs.size());
    int count=static_cast<int>(end-firstLeg_);
    int step=std::min(143,(c.h-325)/count);
    auto at=query_.departure.value_or(0);
    for (std::size_t i=0;i<firstLeg_;++i) at+=plan.legs[i].waitSeconds+plan.legs[i].durationSeconds;
    int y=211;
    for (auto i=firstLeg_;i<end;++i) {
        const auto& leg=plan.legs[i];
        const auto& first=leg.points.front();
        bool ride=leg.kind==LegKind::Ride;
        int action=RideLeg+static_cast<int>(i);
        auto color=ride?lineColor(leg.name):soft;
        c.path({{39.,double(y+7)},{39.,double(y+step-7)}},color,ride?4:3,!ride);
        c.dot(39,y,7,ink); c.dot(39,y,3.8,white);
        c.text(61,y-17,226,34,wide(first.stationName),18,ink,true);
        if (scheduled_) c.text(265,y-17,104,34,timeLabel(at),15,soft,false,DT_RIGHT);
        int mid=y+step/2;
        if (ride) {
            if (c.hover==action) c.box(56,mid-31,319,68,ice,10);
            c.badge(66,mid-23,74,leg.name,26);
            c.text(155,mid-25,166,30,durationText(leg.durationSeconds),15,ink);
            CString note=wide(first.nodeName);
            if (leg.waitSeconds) note+=L"   候车 "+durationText(leg.waitSeconds);
            c.text(66,mid+5,274,26,note,14,soft);
            c.chevron(354,mid,blue,true);
            c.hit(50,mid-33,328,71,action);
        } else c.text(66,mid-17,293,34,L"步行 "+metersText(leg.distanceMeters)+L"    "+durationText(leg.durationSeconds),16,soft);
        at+=leg.waitSeconds+leg.durationSeconds;
        y+=step;
    }
    c.dot(39,y,7,end==plan.legs.size()?red:ink); c.dot(39,y,3.8,white);
    c.text(61,y-17,210,34,wide(plan.legs[end-1].points.back().stationName),18,ink,true);
    if (scheduled_) c.text(265,y-17,104,34,timeLabel(at),15,soft,false,DT_RIGHT);
    if (firstLeg_) c.button(26,c.h-58,100,38,L"上一段",EarlierLegs);
    if (end<plan.legs.size()) c.button(270,c.h-58,100,38,L"下一段",LaterLegs);
}

} // namespace smarttransit::desktop
