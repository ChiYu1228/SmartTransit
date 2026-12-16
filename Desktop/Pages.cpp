#include "MainFrame.h"

#include <algorithm>

namespace smarttransit::desktop {
using ui::take;
using std::to_string;

CString timeLabel(std::int64_t t)
{
    CString value;
    value.Format(L"%02d:%02d",int(t/3600%24),int(t/60%60));
    if (t%60) {
        CString sec;
        sec.Format(L":%02d",int(t%60));
        value+=sec;
    }
    return value;
}

CString weekday(int day)
{
    const wchar_t* days[]={L"周一",L"周二",L"周三",L"周四",L"周五",L"周六",L"周日"};
    return days[(day-1)%7];
}

CString durationText(std::int64_t seconds)
{
    if (seconds<60) return wide(to_string(seconds)+" 秒");
    auto text=to_string(seconds/60)+(seconds%60?" 分 "+to_string(seconds%60)+" 秒":" 分钟");
    return wide(text);
}

CString metersText(std::int64_t meters)
{
    if (meters<1000) return wide(to_string(meters)+" 米");
    CString result;
    result.Format(L"%.1f 公里",meters/1000.);
    return result;
}

// 导航和页面分开绘制。公交图直接用满窗口高度。
void MainFrame::drawNav(Canvas& c)
{
    c.box(0,0,rail,c.h,RGB(248,250,253));
    c.box(19,19,44,44,blue,14);
    c.path({{29,49},{29,42},{40,42},{47,33},{53,33}},white,3);
    for (auto p : Path{{29,49},{53,33}}) {
        c.dot(p.x,p.y,4.5,white);
        c.dot(p.x,p.y,2,blue);
    }
    int step=std::min(95,(c.h-200)/6);
    double pos=oldPage_+(int(page_)-oldPage_)*reveal_;
    c.box(9,95+pixel(step*pos),64,68,RGB(227,237,255),15);
    const wchar_t* names[]={L"出行",L"运行",L"线网",L"统计",L"管理"};
    for (int i=0;i<5;++i) {
        int y=95+i*step;
        int action=Navigation+i;
        bool hot=c.hover==action;
        if (hot && i!=page_) c.box(9,y,64,68,ice,15);
        COLORREF color=i==page_||hot?blue:soft;
        double v=y+23.;
        if (i==Plan) {
            c.path({{33,v+7},{46,v+7},{50,v+3},{46,v},{36,v},{32,v-4},{36,v-8},{48,v-8}},color,2);
            for (auto p : Path{{33,v+7},{48,v-8}}) {
                c.dot(p.x,p.y,4,color); c.dot(p.x,p.y,1.8,white);
            }
        } else if (i==Map) c.bus(41,v,24,color);
        else if (i==Browse) {
            c.path({{30,v-7},{37,v-10},{45,v-7},{52,v-10},{52,v+7},{45,v+10},{37,v+7},{30,v+10},{30,v-7}},color,1.8);
            c.stroke(37,v-9,37,v+7,color,1.8);
            c.stroke(45,v-6,45,v+9,color,1.8);
        } else if (i==Stats) {
            for (int j=0;j<3;++j) c.stroke(33+j*8,v+8,33+j*8,v-j*5,color,4.5);
        } else {
            for (int j : {-1,0,1}) {
                c.stroke(31,v+j*8,51,v+j*8,color,2);
                c.dot(j?37:46,v+j*8,3.7,color);
                c.dot(j?37:46,v+j*8,1.6,white);
            }
        }
        c.text(4,y+37,74,25,names[i],14,color,i==page_,DT_CENTER);
        c.hit(8,y,66,68,action);
    }
    bool guest=stats_.role==Role::Guest;
    int y=c.h-64;
    c.dot(41,y,16,c.hover==Account || c.hover==SignOut?ice:RGB(226,232,242));
    c.dot(41,y-4,4.8,soft);
    c.stroke(36,y+6,46,y+6,soft,7);
    c.text(0,y+18,rail,29,guest?L"登录":L"退出",14,soft,false,DT_CENTER);
    c.hit(5,y-23,rail-10,73,guest?Account:SignOut);
    c.stroke(rail-1,0,rail-1,c.h,line);
}

void MainFrame::draw(Canvas& c)
{
    c.box(0,0,c.w+1,c.h+1,white);
    drawNav(c);
    c.inset=rail;
    c.w-=rail;
    int saved=c.dc.SaveDC();
    c.dc.IntersectClipRect(c.screenX(0),0,c.screenX(c.w+1),c.px(c.h+1));
    if (page_>Browse) beginSide(c);
    switch (page_) {
    case Plan: drawPlan(c); break;
    case Map: drawRoute(c); break;
    case Browse: drawBrowse(c); break;
    case Stats: drawStats(c); break;
    case Manage: drawManage(c); break;
    }
    c.dc.RestoreDC(saved);
}

// 地图先按当前可见宽度绘制，侧栏随分界线一起滑动。
bool MainFrame::beginSide(Canvas& c)
{
    if (page_<=Browse) {
        if (!side_) return false;
        c.inset+=side_-pane;
        if (panel_) { drawPanel(c); return false; }
    }
    if (page_>Browse && panel_==Day) {
        int x=c.w-pane-190;
        c.text(30,12,x-34,46,inputError_.IsEmpty()?L"运营日    第 1 天为周一":inputError_,
               17,inputError_.IsEmpty()?ink:red,true);
        c.inset+=x;
        editBox(c,10);
        c.inset-=x;
        c.button(c.w-191,15,80,40,L"取消",Back);
        c.button(c.w-101,15,80,40,L"确定",EnterValue,true);
        return true;
    }
    int width=page_<=Browse?pane:c.w;
    if (!(page_==Plan && details_)) {
        c.text(25,3,155,bar,city_.city.empty()?CString(L"城市公交"):wide(city_.city+"公交"),22,ink,true);
        if (simulating_ && page_!=Map) c.button(width-237,19,88,34,L"结束模拟",End);
        int x=width-143;
        c.text(x,7,101,59,weekday(day_)+wide("  ·  第 "+to_string(day_)+" 天"),14,c.hover==Day?blue:soft,false,DT_RIGHT);
        c.chevron(x+113,36);
        c.hit(x,12,129,47,Day);
    }
    return true;
}

void MainFrame::drawMap(Canvas& c, CRect area, const MapRoute& route, const TripPosition* car)
{
    // 在线网列表悬停即可预览，全程只用已加载的线路。
    const LineInfo* highlight=nullptr;
    if (page_==Browse && c.hover>=BrowseLine && c.hover<BrowseLine+pageSize) {
        int i=browseIndex(c.hover);
        if (i<int(lines_.size())) highlight=&lines_[i];
    }
    bool network=page_==Browse || panel_==ChooseFrom || panel_==ChooseTo;
    int hover=c.hover;
    if (panel_==StationCard) c.hover=Marker+stationRow_;
    if (panel_==LookupStation || panel_==ChooseFrom || panel_==ChooseTo) {
        bool onRow=hover>=Choice && hover<Preference;
        int row=onRow?topRow_+hover-Choice:cursor_;
        if (row>=0 && row<int(matches_.size()) && (onRow || (hover<Marker && input_.GetWindowTextLength())))
            c.hover=Marker+rows_[matches_[row]].index;
    }
    city_.draw(c,area,route,reveal_,car,network,Marker,highlight);
    c.hover=hover;
    c.stroke(area.left,0,area.left,c.h,line);
    if (!panel_) {
        int left=area.right-137;
        auto color=c.hover==ToggleMap?blue:ink;
        c.box(left+1,22,117,40,RGB(209,217,223),10);
        c.box(left,20,117,40,c.hover==ToggleMap?ice:white,10);
        if (expanded_) c.chevron(left+19,40,color,true);
        else c.path({{left+21.,35},{left+16.,40},{left+21.,45}},color,1.8);
        c.text(left+27,20,82,40,expanded_?L"显示侧栏":L"展开地图",15,color,false,DT_CENTER);
        c.hit(left,20,117,40,ToggleMap);
    }
    const int x=area.right-62, y=area.bottom-150;
    c.box(x+1,y+2,42,130,RGB(203,209,213),7);
    c.box(x,y,42,130,white,7);
    for (int i=0;i<3;++i) {
        int cy=y+i*43+22;
        int action=i==0?ZoomIn:i==1?ZoomOut:Fit;
        if (c.hover==action) c.box(x+2,cy-19,38,38,ice,4);
        if (i<2) {
            c.stroke(x+14,cy,x+28,cy,ink,1.8);
            if (!i) c.stroke(x+21,cy-7,x+21,cy+7,ink,1.8);
        } else {
            for (int a : {-1,1}) for (int b : {-1,1}) {
                double xx=x+21+7.*a, yy=cy+7.*b;
                c.path({{xx-5*a,yy},{xx,yy},{xx,yy-5*b}},ink,1.6);
            }
        }
        if (i<2) c.stroke(x+8,cy+21,x+34,cy+21,line);
        c.hit(x,cy-21,42,42,action);
    }
    int width=city_.city.empty()?86:150;
    c.box(area.left+14,area.bottom-33,width,23,white,3);
    c.text(area.left+14,area.bottom-33,width,23,city_.city.empty()?L"线路示意图":L"模拟线路 · 非实时公交",13,soft,false,DT_CENTER);
    c.stroke(area.left,area.bottom-1,c.w,area.bottom-1,line);
}

void MainFrame::drawBrowse(Canvas& c)
{
    drawMap(c,{side_,0,c.w,c.h},{});
    if (!beginSide(c)) return;
    c.button(24,bar+7,169,46,L"查线路",LookupLine,true);
    c.button(205,bar+7,169,46,L"查站点",LookupStation);
    c.text(25,bar+66,160,44,L"全部线路",16,ink,true);
    c.text(160,bar+66,213,44,wide(to_string(stats_.lines)+" 条线路   "+to_string(stats_.stations)+" 个站"),14,soft,false,DT_RIGHT);
    int y=bar+110, step=std::min(82,(c.h-y-(lines_.size()>pageSize?62:12))/pageSize);
    for (std::size_t i=firstLine_;i<std::min(firstLine_+pageSize,lines_.size());++i) {
        int action=BrowseLine+static_cast<int>(i-firstLine_);
        const auto& l=lines_[i];
        const auto& p=l.patterns.front();
        bool loop=p.direction!=RouteDirection::Outbound && p.direction!=RouteDirection::Inbound;
        if (c.hover==action) c.box(12,y+2,pane-24,step-4,ice,10);
        if (i!=firstLine_) c.stroke(112,y,pane-25,y,line);
        c.badge(26,y+step/2-14,71,l.line.number,28);
        std::string end=loop?" 环行 · "+to_string(p.stops.size())+" 站":" → "+p.stops.back().stationName;
        c.text(112,y,pane-163,step,wide(p.stops.front().stationName+end),16,ink);
        c.chevron(pane-35,y+step/2,soft,true);
        c.hit(0,y,pane,step,action);
        y+=step;
    }
    if (firstLine_) c.button(26,c.h-50,100,34,L"上一页",PageBack);
    if (lines_.size()>pageSize) c.text(133,c.h-50,130,34,wide(to_string(firstLine_/pageSize+1)+" / "+to_string((lines_.size()+pageSize-1)/pageSize)),15,soft,false,DT_CENTER);
    if (firstLine_+pageSize<lines_.size()) c.button(265,c.h-50,100,34,L"下一页",PageNext);
}

void MainFrame::drawStats(Canvas& c)
{
    const int left=54, range=c.w-left*2;
    auto stats=take(app_.operationStats(day_));
    c.text(left,bar+21,480,47,L"运营统计",26,ink,true);
    c.text(left+169,bar+26,500,40,wide(to_string(stats_.lines)+" 条线路    "+to_string(stats_.stations)+" 座车站    "+to_string(stats_.vehicles)+" 辆车"),15,soft);
    auto rows=take(app_.runRecords(day_,{},order_));
    recordCount_=static_cast<int>(rows.size());
    recordsPerPage_=std::max(1,(c.h-bar-311)/50);
    int pages=std::max(1,(recordCount_+recordsPerPage_-1)/recordsPerPage_);
    int page=std::min(pages-1,firstRecord_/recordsPerPage_);
    firstRecord_=page*recordsPerPage_;
    if (pages>1) {
        if (page) c.button(c.w-left-278,bar+26,88,38,L"上一页",PageBack);
        c.text(c.w-left-190,bar+26,102,38,wide(to_string(page+1)+" / "+to_string(pages)),15,soft,false,DT_CENTER);
        if (page+1<pages) c.button(c.w-left-88,bar+26,88,38,L"下一页",PageNext);
    }
    c.stroke(left,bar+85,c.w-left,bar+85,ink,1.5);
    const wchar_t* titles[]={L"计划班次",L"上车人次",L"已登记",L"延误",L"取消"};
    std::int64_t counts[]={std::int64_t(stats.trips),stats.boardings,std::int64_t(stats.recorded),
                           std::int64_t(stats.delayed),std::int64_t(stats.cancelled)};
    for (int i=0;i<5;++i) {
        int x=left+range*i/5;
        if (i) c.stroke(x-23,bar+108,x-23,bar+178,line);
        c.text(x,bar+98,190,34,titles[i],15,soft);
        c.text(x,bar+132,range/5-32,52,wide(to_string(counts[i])),33,i>2 && counts[i]?red:ink,true);
    }
    const wchar_t* sort[]={L"计划发车",L"延误优先",L"客流优先"};
    c.text(left,bar+205,200,45,L"运行记录",19,ink,true);
    for (int i=0;i<3;++i)
        c.button(c.w-left-(3-i)*119,bar+208,112,37,sort[i],Order+i,static_cast<int>(order_)==i);
    int y=bar+260;
    c.box(left,y,range,42,paper);
    int col[]={2,12,23,33,47,60,72,84};
    const wchar_t* headers[]={L"记录",L"线路",L"班次",L"车辆编号",L"计划发车",L"实际发车",L"发车偏移",L"上车人次"};
    for (int i=0;i<8;++i) {
        col[i]=left+col[i]*range/100;
        c.text(col[i],y,143,42,headers[i],15,soft);
    }
    int step=std::min(64,(c.h-y-50)/recordsPerPage_);
    if (rows.empty()) c.text(left,y+107,range,55,L"当天没有已登记的运行记录",17,soft,false,DT_CENTER);
    y+=42;
    int maxPeople=1;
    for (const auto& row:rows) maxPeople=std::max(maxPeople,row.record.boardings);
    int end=std::min(firstRecord_+recordsPerPage_,recordCount_);
    for (int i=firstRecord_;i<end;++i) {
        const auto& row=rows[i];
        const auto& r=row.record;
        const auto trip=take(app_.getTrip(r.tripId));
        auto number=take(app_.getLine(trip.lineId)).line.number;
        auto bus=take(app_.getVehicle(trip.trip.vehicleId));
        c.text(col[0],y,97,step,wide("#"+to_string(row.id.value)),15,soft);
        c.badge(col[1],y+(step-25)/2,72,number);
        c.text(col[2],y,97,step,wide("#"+to_string(trip.id.value)));
        c.text(col[3],y,131,step,wide(bus.fleetNumber));
        c.text(col[4],y,118,step,timeLabel(trip.trip.departureSeconds));
        c.text(col[5],y,111,step,trip.departure?timeLabel(*trip.departure):L"已取消",16,r.cancelled?red:ink);
        CString offset=r.cancelled?L"—":L"准点";
        if (!r.cancelled && r.delaySeconds)
            offset=wide((r.delaySeconds>0?"+":"")+to_string(r.delaySeconds)+" 秒");
        c.text(col[6],y,111,step,offset,15,r.delaySeconds?amber:soft);
        c.text(col[7],y,62,step,wide(to_string(r.boardings)),16,ink,true);
        c.box(col[7]+64,y+step/2-3,pixel(74.*r.boardings/maxPeople),6,blue,2);
        y+=step;
        c.stroke(left,y,c.w-left,y,line);
    }
}

void MainFrame::drawManage(Canvas& c)
{
    int x=330;
    c.box(0,bar,x,c.h-bar,paper);
    c.text(38,bar+30,260,54,L"数据管理",25,ink,true);
    c.text(38,c.h-108,260,36,stats_.role==Role::Administrator?L"管理员":stats_.role==Role::Passenger?L"乘客":L"访客",17,ink,true);
    c.text(38,c.h-70,261,31,stats_.storage==StorageMode::Memory?L"内存演示":stats_.storage==StorageMode::File?L"本地存档":L"MySQL 存档",15,soft);
    c.chevron(284,c.h-55,soft,true);
    c.hit(30,c.h-78,270,49,ShowStorage);
    bool allowed=stats_.role==Role::Administrator;
    const auto& groups=ui::menus();
    for (int i=1;i<=4;++i) {
        int y=bar+116+(i-1)*61;
        if (i==menu_ || c.hover==Group+i) c.box(25,y,280,52,i==menu_?white:ice,6);
        if (i==menu_) c.box(25,y+11,4,30,blue);
        c.text(47,y,220,52,wide(groups[i].title),17,menu_==i?blue:ink,i==menu_);
        c.hit(25,y,280,52,Group+i);
    }
    x+=56;
    int width=c.w-x-65;
    if (screen_.active()) {
        screen_.draw(c,x,width,AcceptStep,CancelStep,Choice);
        return;
    }
    c.text(x,bar+35,width-200,48,wide(groups[menu_].title),24,ink,true);
    if (!allowed) c.button(c.w-203,bar+38,138,42,L"管理员登录",Account,true);
    c.stroke(x,bar+110,c.w-65,bar+110,ink,1.5);
    int y=bar+111;
    for (std::size_t i=0;i<groups[menu_].commands.size();++i) {
        int action=allowed?Run+static_cast<int>(i):Account;
        if (allowed && c.hover==action) c.box(x,y,width,66,ice);
        c.text(x+10,y,width-90,66,wide(groups[menu_].commands[i].title),17,allowed?ink:soft);
        c.chevron(c.w-90,y+33,allowed?blue:soft,true);
        c.stroke(x,y+66,c.w-65,y+66,line);
        c.hit(x,y,width,66,action);
        y+=67;
    }
    if (!allowed) c.text(x,y+10,width,41,L"当前为只读模式，登录管理员账号后可编辑。",15,soft);
}

} // namespace smarttransit::desktop
