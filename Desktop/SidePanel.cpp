#include "MainFrame.h"

#include <algorithm>
#include <stdexcept>

namespace smarttransit::desktop {
using ui::take;
using std::to_string;

void MainFrame::closePanel()
{
    if (!panel_) return;
    if (panel_==ChooseFrom || panel_==ChooseTo) {
        city_.fit(itinerary_);
        startTimer();
    }
    panel_=0;
    hover_=0;
    if (input_.GetSafeHwnd()) input_.ShowWindow(SW_HIDE);
    SetFocus();
    Invalidate(FALSE);
}

void MainFrame::stationRows()
{
    const auto& s=stations_.at(stationRow_);
    panelTitle_=wide(s.name);
    for (const auto& route : take(app_.linesAt(s.id))) {
        for (int i=0;i<int(lines_.size());++i) {
            if (lines_[i].line.id!=route.id) continue;
            if (stationLines_.size()<pageSize) stationLines_.push_back(i);
            else rows_.push_back({wide(route.number),L"查看线路",i});
        }
    }
    if (stationLines_.empty()) rows_.push_back({L"暂无停靠线路",L"",-1});
    std::vector<WalkInfo> walks;
    for (const auto& n : take(app_.nodesAt(s.id))) {
        const auto links=take(app_.walksFrom(n.id));
        if (links.empty() || !n.open)
            rows_.push_back({wide(n.name),n.open?L"开放":L"暂停使用",-1});
        walks.insert(walks.end(),links.begin(),links.end());
    }
    // 站内往返条件完全相同的通道合并展示，业务层仍然保留两条有向边。
    for (const auto& w : walks) {
        const auto& a=w.edge;
        bool both=false;
        for (const auto& other : walks) {
            const auto& b=other.edge;
            if (a.from==b.to && a.to==b.from && a.name==b.name && w.open==other.open &&
                a.distanceMeters==b.distanceMeters && a.walkSeconds==b.walkSeconds) {
                both=true;
                break;
            }
        }
        if (both && a.from.value>a.to.value) continue;
        auto label=city_.nodeLabel(a.from,s.id)+(both?L" ↔ ":L" → ")+city_.nodeLabel(a.to,s.id);
        auto note=wide(a.name)+L"    "+metersText(a.distanceMeters)+L"    "+durationText(a.walkSeconds);
        rows_.push_back({label,w.open?note:L"已关闭    "+note,-1});
    }
}

// 只在打开面板时读数据。搜索后的行号通过 matches_ 映射回原记录。
void MainFrame::openPanel(int action)
{
    fromSearch_=action==StationCard && (panel_==LookupStation || (panel_==StationCard && fromSearch_));
    if (panel_==LookupStation && fromSearch_) input_.GetWindowText(stationSearch_);
    closePanel();
    expandMap(false);
    running_=false;
    panel_=action;
    hover_=0;
    rows_.clear();
    stationLines_.clear();
    hint_.Empty();
    inputError_.Empty();
    CString initial;
    editingValue_=action==Time || action==Day || action==Seek;

    if (action==ChooseFrom || action==ChooseTo || action==LookupStation) {
        city_.fit({});
        startTimer();
        panelTitle_=action==ChooseFrom?L"选择起点":action==ChooseTo?L"选择终点":L"查找站点";
        hint_=L"输入站名或编号";
        for (int i=0;i<int(stations_.size());++i) {
            const auto& s=stations_[i];
            CString note=s.underMaintenance?L"维修中":L"";
            for (const auto& l:take(app_.linesAt(s.id))) {
                if (!note.IsEmpty()) note+=L"  ·  ";
                note+=wide(l.number);
            }
            if (note.IsEmpty()) note=L"暂无停靠线路";
            rows_.push_back({wide(s.name),note,i});
        }
    } else if (action==SelectLine || action==LookupLine || action==StationCard) {
        if (action==StationCard) {
            stationRows();
        } else {
            panelTitle_=L"选择线路";
            hint_=L"输入路号或首末站";
            for (int i=0;i<int(lines_.size());++i) {
                const auto& l=lines_[i];
                const auto& stops=l.patterns.front().stops;
                auto note=stops.front().stationName;
                if (l.patterns.front().direction==RouteDirection::Outbound ||
                    l.patterns.front().direction==RouteDirection::Inbound) note+=" → "+stops.back().stationName;
                else note+=" 环行";
                rows_.push_back({wide(l.line.number),wide(note),i});
            }
        }
    } else if (action==SelectTrip) {
        panelTitle_=L"选择班次";
        hint_=L"输入时间或车辆编号";
        for (int i=0;i<int(trips_.size());++i) {
            const auto& t=trips_[i];
            CString note=wide(take(app_.getVehicle(t.trip.vehicleId)).fleetNumber);
            if (!t.departure) note+=L"   已取消";
            else if (t.record && t.record->record.delaySeconds) note+=L"   实发 "+timeLabel(*t.departure);
            rows_.push_back({timeLabel(t.trip.departureSeconds),note,i});
        }
    } else if (action==SelectPattern || action==Schedule) {
        panelTitle_=action==Schedule?L"线路与时段":L"行驶方向";
        if (action==Schedule) {
            CString fare;
            fare.Format(L"票价 %.2f 元",current_.line.fareCents/100.);
            rows_.push_back({wide(current_.line.number),fare,-1});
        }
        for (int i=0;i<int(current_.patterns.size());++i) {
            const auto& path=current_.patterns[i];
            bool loop=path.direction!=RouteDirection::Outbound && path.direction!=RouteDirection::Inbound;
            auto label=ui::directionText(path.direction);
            auto end=loop?path.stops[1].stationName+"方向":path.stops.back().stationName;
            rows_.push_back({wide(label),wide(path.stops.front().stationName+" → "+end),i});
            if (action==SelectPattern) continue;
            auto plans=take(app_.servicePlans(path.id));
            if (plans.empty()) rows_.push_back({L"暂无运营计划",L"",-1});
            for (const auto& plan : plans) for (const auto& slot : plan.periods) {
                auto title=weekday(plan.weekday)+L"   "+wide(ui::timeText(slot.startSeconds)+" — "+ui::timeText(slot.endSeconds));
                rows_.push_back({title,L"每 "+durationText(slot.headwaySeconds)+L" 一班",-1});
            }
            for (const auto& s : path.stops)
                rows_.push_back({wide(s.stationName),wide(s.platformName)+(s.open?L"":L"   通过不停"),-1});
            if (loop) rows_.push_back({wide(path.stops.front().stationName),L"返回起点",-1});
        }
    } else if (action==More) {
        panelTitle_=L"完整站序";
        for (const auto& leg : plans_.at(chosen_).legs) {
            for (const auto& point : leg.points) {
                CString note=wide(leg.name+"   ·   "+point.nodeName);
                if (!point.open) note+=L"   通过不停";
                rows_.push_back({wide(point.stationName),note,-1});
            }
        }
    } else if (editingValue_) {
        panelTitle_=action==Time?L"出发时间":action==Day?L"运营日":L"跳转时刻";
        hint_=action==Day?L"第 1 天为周一":L"时:分 或 时:分:秒";
        auto at=action==Time?seconds_:std::max<std::int64_t>(0,clock_.now()-SimulationClock::at(day_,0));
        auto full=ui::timeText(at);
        initial=action==Day?wide(to_string(day_)):wide(to_string(at/3600)+":"+full.substr(full.size()-5));
    }
    if (!hint_.IsEmpty()) {
        if (!input_.GetSafeHwnd()) {
            input_.Create(WS_CHILD|ES_AUTOHSCROLL,CRect(0,0,0,0),this,901);
            input_.SetLimitText(80);
        }
        input_.SetWindowText(initial);
        input_.SetCueBanner(hint_,TRUE);
        input_.SetSel(0,-1);
    }
    OnFilter();
}

// 使用原生编辑框，保留中文输入法、选中、复制粘贴。
void MainFrame::editBox(Canvas& c,int y)
{
    c.box(23,y,pane-46,50,RGB(133,169,235),11);
    c.box(24,y+1,pane-48,48,white,10);
    int size=c.px(18);
    if (size!=fontSize_) {
        fontSize_=size;
        input_.SetFont(nullptr,FALSE);
        inputFont_.DeleteObject();
        inputFont_.CreateFont(-size,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei");
        input_.SetFont(&inputFont_);
    }
    if (!editingValue_) {
        c.dot(46,y+23,7.6,soft);
        c.dot(46,y+23,5.7,white);
        c.stroke(51,y+28,56,y+33,soft,1.9);
        if (input_.GetWindowTextLength()) {
            c.dot(351,y+25,10,c.hover==ClearSearch?blue:soft);
            c.stroke(348,y+22,354,y+28,white,1.6);
            c.stroke(354,y+22,348,y+28,white,1.6);
            c.hit(330,y+3,43,44,ClearSearch);
        }
    }
    CRect pos(c.screenX(editingValue_?40:69),c.px(y+13),
              c.screenX(editingValue_?pane-40:330),c.px(y+40));
    CRect old;
    input_.GetWindowRect(&old);
    ScreenToClient(&old);
    if (side_==pane && pos!=old) input_.MoveWindow(pos);
    if (side_==pane && !(input_.GetStyle()&WS_VISIBLE)) {
        input_.ShowWindow(SW_SHOW);
        input_.SetFocus();
    }
}

void MainFrame::OnFilter()
{
    CString key;
    if (!hint_.IsEmpty()) input_.GetWindowText(key);
    key.Trim();
    key.MakeLower();
    inputError_.Empty();
    matches_.clear();
    for (int i=0;i<int(rows_.size());++i) {
        CString s=rows_[i].name+L" "+rows_[i].note;
        if (panel_==ChooseFrom || panel_==ChooseTo || panel_==LookupStation)
            s=rows_[i].name+wide(" #"+to_string(stations_[rows_[i].index].id.value));
        s.MakeLower();
        if (key.IsEmpty() || s.Find(key)>=0) matches_.push_back(i);
    }
    scroll_={};
    cursor_=topRow_=0;
    Invalidate(FALSE);
}

void MainFrame::acceptRow(int row)
{
    int action=panel_;
    if (editingValue_) {
        CString text;
        input_.GetWindowText(text);
        try {
            if (action==Day) {
                std::istringstream in(utf8(text));
                int day;
                if (!(in>>day) || day<1 || !(in>>std::ws).eof()) throw std::runtime_error("请输入正整数");
                endSimulation();
                day_=day;
                refresh();
            } else {
                auto at=ui::parseTime(utf8(text));
                if (action==Time) { scheduled_=true; seconds_=at; plan(); }
                else seekTo(SimulationClock::at(day_,at));
            }
        } catch (const std::exception& e) { inputError_=wide(e.what()); return; }
        closePanel();
        return;
    }
    if (row<0 || row>=int(matches_.size())) return;
    int i=rows_[matches_[row]].index;
    if (i<0) return;
    if (action==LookupStation) {
        stationRow_=i;
        openPanel(StationCard);
        return;
    }
    closePanel();
    if (action==ChooseFrom || action==ChooseTo) {
        (action==ChooseFrom?query_.from:query_.to)=stations_[i].id;
        plan();
    } else {
        endSimulation();
        if (action==SelectTrip) selectTrip(i);
        else if (action==SelectPattern || action==Schedule) loadLine(current_.line.id,i);
        else { loadLine(lines_[i].line.id); navigate(Map); }
    }
}

void MainFrame::drawPanel(Canvas& c)
{
    c.box(0,0,pane,c.h,white);
    c.button(22,19,70,38,L"返回",Back);
    c.text(110,13,264,50,panelTitle_,21,ink,true);
    int y=79;
    if (panel_==StationCard) {
        c.button(22,y,169,44,L"设为起点",SetFrom);
        c.button(205,y,169,44,L"设为终点",SetTo,true);
        y+=70;
        if (!stationLines_.empty()) {
            c.text(24,y,pane-48,32,L"停靠线路",15,soft);
            y+=42;
            for (int i=0;i<int(stationLines_.size());++i) {
                int left=24+(i%5)*72, top=y+(i/5)*44;
                if (c.hover==BrowseLine+i) c.box(left-4,top-4,70,40,ice,9);
                c.badge(left,top,62,lines_[stationLines_[i]].line.number,32);
                c.hit(left-3,top-4,68,40,BrowseLine+i);
            }
            y+=44*((int(stationLines_.size())+4)/5)+9;
        }
        c.stroke(24,y,pane-24,y,line);
        c.text(24,y+14,pane-48,34,L"站台与通道",15,soft);
        y+=55;
    }
    if (!hint_.IsEmpty()) { editBox(c,y); y+=65; }
    if (editingValue_) {
        c.text(25,y,344,36,inputError_.IsEmpty()?hint_:inputError_,15,inputError_.IsEmpty()?soft:red);
        c.button(23,y+57,350,47,L"确定",EnterValue,true);
        return;
    }
    if (matches_.empty()) c.text(25,y+10,344,40,L"没有找到匹配项",17,soft);
    int count=static_cast<int>(matches_.size());
    int step=64;
    visibleRows_=std::max(1,(c.h-y-62)/step);
    topRow_=std::clamp(topRow_,0,std::max(0,count-visibleRows_));
    double offset=scrollPosition(topRow_);
    int start=y, bottom=y+visibleRows_*step;
    int saved=c.dc.SaveDC();
    c.dc.IntersectClipRect(c.screenX(0),c.px(start),c.screenX(pane),c.px(bottom));
    for (int row=int(offset);row<count && row<offset+visibleRows_;++row) {
        y=start+pixel((row-offset)*step);
        int i=row-topRow_;
        const auto& r=rows_[matches_[row]];
        bool hovering=c.hover>=Choice && c.hover<Preference;
        bool hot=hovering?c.hover==Choice+i:(cursor_==row && !hint_.IsEmpty());
        if (hot && r.index>=0) c.box(16,y,pane-32,step-3,ice,11);
        c.text(32,y+4,304,28,r.name,17,hot?blue:ink,true);
        c.text(32,y+30,330,26,r.note,14,soft);
        if (r.index>=0) {
            c.chevron(354,y+30,hot?blue:soft,true);
            if (i>=0 && i<visibleRows_ && y>=start && y+step<=bottom) c.hit(16,y,pane-32,step,Choice+i);
        }
    }
    c.dc.RestoreDC(saved);
    if (count>visibleRows_) {
        if (topRow_) c.button(24,c.h-53,88,36,L"上一页",PageBack);
        c.text(111,c.h-53,176,36,wide(to_string(topRow_+1)+" – "+to_string(topRow_+visibleRows_)+"  /  "+to_string(count)),14,soft,false,DT_CENTER);
        if (topRow_+visibleRows_<count) c.button(286,c.h-53,88,36,L"下一页",PageNext);
    }
}

} // namespace smarttransit::desktop
