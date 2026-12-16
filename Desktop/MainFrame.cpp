#include "MainFrame.h"

#include <algorithm>

namespace smarttransit::desktop {
using ui::take;

MainFrame::MainFrame(ISmartTransit& core, std::string file)
    : app_(core), file_(std::move(file)), screen_(*this), session_(core, screen_) {}

void MainFrame::begin()
{
    refresh();
    animate();
}

void MainFrame::refresh()
{
    stats_ = take(app_.networkStats());
    stations_ = take(app_.searchStations());
    lines_.clear();
    for (const auto& line : take(app_.searchLines())) lines_.push_back(take(app_.getLine(line.id)));
    city_.rebuild(app_,stations_,lines_,stats_.storage == StorageMode::MySQL ? "" : file_);
    firstLine_ = 0;
    firstRecord_=0;
    if (!stations_.empty()) {
        auto resolve = [&](StationId id, const char* fallback, StationId first) {
            for (const auto& s : stations_) if (s.id == id) return id;
            for (const auto& s : stations_) if (s.name == fallback) return s.id;
            return first;
        };
        query_.from = resolve(query_.from, "大学城", stations_.front().id);
        query_.to = resolve(query_.to, "图书馆", stations_.back().id);
    }
    plan();
    LineId id;
    for (const auto& item : lines_) {
        if (item.line.number == "环6路" || !id.isValid()) id = item.line.id;
        if (item.line.id == current_.line.id) { id = item.line.id; break; }
    }
    loadLine(id, current_.line.id == id ? direction_ : 0);
    Invalidate(FALSE);
}

void MainFrame::plan()
{
    details_=false;
    query_.departure.reset();
    if (scheduled_) query_.departure = SimulationClock::at(day_, seconds_);
    plans_.clear();
    if (!stations_.empty()) plans_ = take(app_.planJourney(query_));
    selectPlan(0);
}

void MainFrame::selectPlan(std::size_t index)
{
    firstLeg_=0;
    oldOption_=int(chosen_%3);
    chosen_=index;
    itinerary_=plans_.empty()?MapRoute{}:city_.journey(plans_.at(index));
    animate();
}

void MainFrame::loadLine(LineId id, std::size_t direction, int serviceDay)
{
    const TripId previous = trips_.empty()?TripId{}:trips_[trip_].id;
    current_ = {};
    profile_ = {};
    route_ = {};
    trips_.clear();
    firstStop_ = 0;
    if (!id.isValid()) return;
    current_ = take(app_.getLine(id));
    direction_ = direction < current_.patterns.size() ? direction : 0;
    auto path = current_.patterns.at(direction_).id;
    profile_ = app_.routeProfile(path);
    if (profile_.ok()) route_=city_.route(*profile_.data,current_.line.number);
    trips_ = take(app_.tripsOnDay(serviceDay?serviceDay:day_, path));
    std::size_t index=0;
    for (std::size_t i=0; i<trips_.size(); ++i)
        if (trips_[i].id==previous) index=i;
    selectTrip(index);
    animate();
}

void MainFrame::selectTrip(std::size_t index)
{
    trip_ = index;
    scroll_={};
    previousStop_=-1;
    if (trips_.empty() || simulating_) return;
    const auto& info = trips_.at(index);
    // 延误班次也从它的实际起点开始演示。
    auto at = info.departure.value_or(SimulationClock::at(info.trip.serviceDay,info.trip.departureSeconds));
    clock_.seek(static_cast<int>(at/86400)+1,static_cast<int>(at%86400));
    fraction_ = 0;
    firstStop_=0;
}

void MainFrame::endSimulation()
{
    running_ = simulating_ = false;
    take(app_.setSimulationTime(std::nullopt));
}

void MainFrame::navigate(Page page)
{
    closePanel();
    expandMap(false);
    details_=false;
    if (page_==page) return;
    scroll_={};
    oldPage_ = page_;
    page_ = page;
    if (page!=Map) running_ = false;
    city_.bounds.SetRectEmpty();
    animate();
}

CString MainFrame::stationLabel(StationId id) const
{
    for (const auto& station : stations_) if (id == station.id) return wide(station.name);
    return L"选择站点";
}


int MainFrame::browseIndex(int action) const
{
    int slot=action-BrowseLine;
    return panel_==StationCard?stationLines_.at(slot):int(firstLine_)+slot;
}

void MainFrame::marker(std::size_t index)
{
    if (panel_==ChooseFrom || panel_==ChooseTo) {
        (panel_==ChooseFrom?query_.from:query_.to)=stations_.at(index).id;
        closePanel();
        plan();
        return;
    }
    if (!panel_ && page_==Map && !trips_.empty() && trips_[trip_].departure) {
        const auto& stops=current_.patterns[direction_].stops;
        for (std::size_t i=0; i<stops.size(); ++i) {
            if (stops[i].stationId==stations_.at(index).id) { jumpToStop(i); return; }
        }
    }
    stationRow_=static_cast<int>(index);
    openPanel(StationCard);
}

void MainFrame::handle(int action)
{
    if (screen_.active()) {
        if (action==AcceptStep || action==CancelStep) screen_.finish(action==AcceptStep);
        else if (action==Choice+8) screen_.scrollChoices(-5);
        else if (action==Choice+9) screen_.scrollChoices(5);
        else if (action>=Choice && action<Choice+8) screen_.chooseRow(action-Choice);
        return;
    }
    if (action >= Navigation && action < Navigation+5) {
        navigate(static_cast<Page>(action-Navigation));
        return;
    }
    if (page_==Stats && (action==PageBack || action==PageNext)) {
        if (action==PageBack) firstRecord_=std::max(0,firstRecord_-recordsPerPage_);
        else if (firstRecord_+recordsPerPage_<recordCount_) firstRecord_+=recordsPerPage_;
        return;
    }
    if (panel_ && (action==PageBack || action==PageNext)) {
        int last=std::max(0,int(matches_.size())-visibleRows_);
        topRow_=std::clamp(topRow_+(action==PageBack?-visibleRows_:visibleRows_),0,last);
        cursor_=topRow_;
        return;
    }
    if (action==Back) {
        if (panel_==StationCard && fromSearch_) {
            openPanel(LookupStation);
            input_.SetWindowText(stationSearch_);
            input_.SetSel(0,-1);
        } else if (panel_) closePanel();
        else details_=false;
        return;
    }
    if (action==ToggleMap) { expandMap(!expanded_); return; }
    if (action==ClearSearch) {
        input_.SetWindowText(L"");
        input_.SetFocus();
        return;
    }
    if (action==EnterValue || (action>=Choice && action<Preference)) {
        acceptRow(action==EnterValue?cursor_:topRow_+action-Choice);
        return;
    }
    if (action==SetFrom || action==SetTo) {
        (action==SetFrom?query_.from:query_.to)=stations_.at(stationRow_).id;
        navigate(Plan);
        plan();
        return;
    }
    if (action==ChooseFrom || action==ChooseTo || action==SelectLine || action==SelectPattern ||
        action==SelectTrip || action==LookupStation || action==LookupLine || action==Schedule ||
        action==Time || action==Seek || action==More || action==Day) {
        openPanel(action);
        return;
    }
    if (action >= Marker) { marker(action-Marker); return; }
    if (action >= Stop) { jumpToStop(action-Stop); return; }
    if (action >= RideLeg && !plans_.empty()) {
        const auto& leg=plans_.at(chosen_).legs.at(action-RideLeg);
        auto info=take(app_.getLine(leg.lineId));
        endSimulation();
        for (std::size_t i=0; i<info.patterns.size(); ++i) {
            if (info.patterns[i].id!=leg.patternId) continue;
            int day=leg.tripId.isValid()?take(app_.getTrip(leg.tripId)).trip.serviceDay:day_;
            loadLine(leg.lineId,i,day);
            for (std::size_t t=0; t<trips_.size(); ++t)
                if (trips_[t].id==leg.tripId) selectTrip(t);
            if (leg.tripId.isValid() && query_.departure) {
                auto when=*query_.departure;
                for (int j=0; j<action-RideLeg; ++j) {
                    const auto& prev=plans_[chosen_].legs[j];
                    when+=prev.waitSeconds+prev.durationSeconds;
                }
                seekTo(when+leg.waitSeconds);
            }
            navigate(Map);
            break;
        }
        return;
    }
    if (action == Account || action == SignOut) {
        running_ = false;
        closePanel();
        if (action == Account) screen_.login(app_,page_==Manage);
        else take(app_.logout());
        stats_ = take(app_.networkStats());
        return;
    }
    if (action==ZoomIn || action==ZoomOut || action==Fit) {
        if (action==Fit) city_.fit({});
        else city_.zoomBy(action==ZoomIn?1.25:.8,city_.bounds.CenterPoint());
        startTimer();
    }
    else if (action==EarlierLegs && firstLeg_>=4) firstLeg_-=4;
    else if (action==LaterLegs && !plans_.empty() && firstLeg_+4<plans_[chosen_].legs.size()) firstLeg_+=4;
    else if (action==EarlierStops) firstStop_=std::max(0,firstStop_-stopCount_);
    else if (action==LaterStops) firstStop_+=stopCount_;
    else if (action >= Preference && action < Preference+4) {
        if (int(query_.preference)==action-Preference) return;
        oldPreference_=int(query_.preference);
        query_.preference = static_cast<RoutePreference>(action-Preference);
        plan();
    } else if (action == Swap) {
        std::swap(query_.from, query_.to);
        plan();
    } else if (action == ToggleSchedule) {
        scheduled_ = !scheduled_;
        plan();
    } else if (action==Previous && chosen_>=3) selectPlan(chosen_/3*3-3);
    else if (action==Next && (chosen_/3+1)*3<plans_.size()) selectPlan(chosen_/3*3+3);
    else if ((action>=PickRoute && action<PickRoute+3) ||
             (action>=OpenRoute && action<OpenRoute+3)) {
        bool open=action>=OpenRoute;
        auto index=chosen_/3*3+action-(open?OpenRoute:PickRoute);
        details_=open || index==chosen_;
        if (index!=chosen_) selectPlan(index);
    } else if (action>=BrowseLine && action<BrowseLine+pageSize) {
        endSimulation();
        loadLine(lines_.at(browseIndex(action)).line.id);
        navigate(Map);
    } else if (action==Play && !trips_.empty() && trips_[trip_].arrival) {
        if (running_) { running_=false; return; }
        if (clock_.now()>=*trips_[trip_].arrival) {
            endSimulation();
            selectTrip(trip_);
        }
        running_=simulating_=true;
        lastTick_=GetTickCount64();
        take(app_.setSimulationTime(clock_.now()));
        startTimer();
    } else if (action==Speed) {
        speed_=speed_==1?15:speed_==15?60:speed_==60?120:1;
    } else if (action==End) {
        endSimulation();
        selectTrip(trip_);
    } else if (action == PageBack && firstLine_ >= pageSize) firstLine_ -= pageSize;
    else if (action == PageNext && firstLine_ + pageSize < lines_.size()) firstLine_ += pageSize;
    else if (action >= Order && action < Order + 3) {
        order_=static_cast<RecordOrder>(action-Order);
        firstRecord_=0;
    }
    else if (action >= Group && action < Group + 5) menu_ = action - Group;
    else if (action == ShowStorage) {
        screen_.show("当前存储", stats_.storage == StorageMode::File ? file_ :
                     stats_.storage == StorageMode::Memory ? "内存演示，关闭后不保存修改。" : "MySQL 事务存档");
    } else if (action >= Run && action < Run + 20) {
        auto before = app_.networkStats().version;
        closePanel();
        screen_.run(session_,ui::menus().at(menu_).commands.at(action - Run));
        if (before != app_.networkStats().version) refresh();
    }
}

} // namespace smarttransit::desktop
