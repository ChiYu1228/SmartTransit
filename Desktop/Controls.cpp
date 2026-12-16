#include "MainFrame.h"
#include "Resources.h"

#include <algorithm>

namespace smarttransit::desktop {

BEGIN_MESSAGE_MAP(MainFrame, CFrameWnd)
    ON_EN_CHANGE(901,&MainFrame::OnFilter)
    ON_EN_CHANGE(IDC_VALUE,&MainFrame::OnFormFilter)
    ON_WM_PAINT()
    ON_WM_CLOSE()
    ON_WM_ERASEBKGND()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
    ON_WM_MOUSEWHEEL()
    ON_WM_KEYDOWN()
    ON_WM_SETCURSOR()
    ON_WM_TIMER()
    ON_WM_GETMINMAXINFO()
    ON_WM_SIZE()
END_MESSAGE_MAP()

// 所有动画和运行时钟共用一个定时器。连续滚动时不重新计时。
void MainFrame::startTimer()
{
    if (!timerOn_) timerOn_=SetTimer(1,16,nullptr)!=0;
}

void MainFrame::expandMap(bool expand)
{
    if (expanded_==expand) return;
    expanded_=expand;
    slideFrom_=side_;
    slideStart_=GetTickCount64();
    startTimer();
}

// 站序和搜索结果共用同一段滚动动画，切换列表时直接定位。
double MainFrame::scrollPosition(int first)
{
    int list=panel_?panel_:int(page_);
    if (list!=scroll_.list) scroll_={list,first,double(first),double(first),0};
    if (first!=scroll_.target) {
        scroll_.from=scroll_.position;
        scroll_.target=first;
        scroll_.start=GetTickCount64();
        startTimer();
    }
    return scroll_.position;
}

void MainFrame::animate()
{
    if (page_==Plan) city_.fit(itinerary_);
    else if (page_==Map) city_.fit(route_);
    else city_.fit({});
    transition_=GetTickCount64();
    reveal_=0;
    startTimer();
}

void MainFrame::seekTo(std::int64_t at)
{
    clock_.seek(static_cast<int>(at/86400)+1,static_cast<int>(at%86400));
    fraction_=0;
    followStop_=true;
    simulating_=true;
    lastTick_=GetTickCount64();
    ui::take(app_.setSimulationTime(clock_.now()));
}

void MainFrame::jumpToStop(std::size_t index)
{
    if (trips_.empty() || !trips_[trip_].departure || !profile_.ok()) return;
    std::size_t i=0;
    for (const auto& p : profile_.data->points) {
        if (!p.stopId.isValid()) continue;
        if (i++==index) {
            seekTo(*trips_[trip_].departure+p.offsetSeconds);
            city_.centerOn(p.nodeId);
            startTimer();
            return;
        }
    }
}

void MainFrame::scrub(int x)
{
    if (trips_.empty() || !trips_[trip_].arrival || track_.Width()<1) return;
    const auto& t=trips_[trip_];
    double ratio=std::clamp((x-track_.left)/static_cast<double>(track_.Width()),0.,1.);
    seekTo(*t.departure+static_cast<std::int64_t>(std::llround(ratio*(*t.arrival-*t.departure))));
    Invalidate(FALSE);
}

void MainFrame::OnTimer(UINT_PTR id)
{
    if (id!=1) return;
    stepAnimations(GetTickCount64());
    Invalidate(FALSE);
}

void MainFrame::stepAnimations(ULONGLONG tick)
{
    // 定时器只触发重绘。按真实经过的毫秒推进，掉帧不影响到站时间。
    if (running_ && !trips_.empty()) {
        const auto& t=trips_[trip_];
        auto ms=(tick-lastTick_)*speed_+fraction_;
        lastTick_=tick;
        auto previous=clock_.now();
        if (!t.arrival || previous+static_cast<std::int64_t>(ms/1000)>=*t.arrival) {
            running_=false;
            if (t.arrival) seekTo(*t.arrival);
        } else {
            clock_.advance(static_cast<int>(ms/1000));
            fraction_=static_cast<int>(ms%1000);
            if (clock_.now()!=previous) app_.setSimulationTime(clock_.now());
        }
    }
    if (scroll_.start) {
        double u=std::min(1.,(tick-scroll_.start)/170.);
        scroll_.position=scroll_.from+(scroll_.target-scroll_.from)*(1-(1-u)*(1-u)*(1-u));
        if (u>=1.) scroll_.start=0;
    }
    if (slideStart_) {
        double u=std::min(1.,(tick-slideStart_)/245.);
        int end=expanded_?0:pane;
        side_=pixel(slideFrom_+(end-slideFrom_)*u*u*(3-2*u));
        if (u>=1.) slideStart_=0;
    }
    double t=std::min(1.,(tick-transition_)/300.);
    reveal_=1-(1-t)*(1-t)*(1-t);
    if (t>=1.) {
        oldPage_=page_;
        oldOption_=int(chosen_%3);
        oldPreference_=int(query_.preference);
    }
    bool moving=city_.advance(tick);
    if (!running_ && !moving && t>=1. && !slideStart_ && !fadeStart_ && !scroll_.start && timerOn_) {
        KillTimer(1);
        timerOn_=false;
    }
}

void MainFrame::OnClose()
{
    // 先结束正在等待的命令，再关闭窗口，避免在读取输入时销毁主窗口。
    if (screen_.active()) screen_.finish(false,true);
    else CFrameWnd::OnClose();
}

void MainFrame::OnPaint()
{
    CPaintDC screen(this);
    CRect rect;
    GetClientRect(&rect);
    if (rect.IsRectEmpty()) return;
    CDC layer;
    layer.CreateCompatibleDC(&screen);
    if (!buffer_.GetSafeHandle()) buffer_.CreateCompatibleBitmap(&screen,rect.Width(),rect.Height());
    auto* old=layer.SelectObject(&buffer_);
    paint(layer,rect.Size(),GetTickCount64());
    screen.BitBlt(0,0,rect.Width(),rect.Height(),&layer,0,0,SRCCOPY);
    layer.SelectObject(old);
}

void MainFrame::paint(CDC& layer,CSize size,ULONGLONG now)
{
    Canvas c(layer,size,hits_,hover_);
    c.pressed=pressed_;
    // 仅切换侧栏内容时保存上一帧。地图保持独立，滚动和输入不触发淡入。
    int state=panel_?panel_:(details_?OpenRoute:int(page_));
    int x=c.px(rail), w=c.px(rail+pane)-x;
    if (side_!=pane || slideStart_ || page_>Browse) state=-1;
    if (lastScreen_!=state) {
        fadeStart_=0;
        oldSide_.DeleteObject();
        if (state>=0 && lastScreen_>=0 && oldSide_.CreateCompatibleBitmap(&layer,w,size.cy)) {
            CDC copy;
            copy.CreateCompatibleDC(&layer);
            auto* old=copy.SelectObject(&oldSide_);
            copy.BitBlt(0,0,w,size.cy,&layer,x,0,SRCCOPY);
            copy.SelectObject(old);
            fadeStart_=now;
            startTimer();
        }
        lastScreen_=state;
    }
    scale_=c.scale;
    try {
        draw(c);
    } catch (const std::exception& e) {
        c.text(35,150,c.w-70,54,wide(e.what()),18,red);
    }
    if (fadeStart_) {
        double t=std::min(1.,(now-fadeStart_)/160.);
        if (t>=1.) {
            fadeStart_=0;
            oldSide_.DeleteObject();
        } else {
            CDC copy;
            copy.CreateCompatibleDC(&layer);
            auto* old=copy.SelectObject(&oldSide_);
            BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(255*(1-t)*(1-t)),0};
            layer.AlphaBlend(x,0,w,size.cy,&copy,0,0,w,size.cy,blend);
            copy.SelectObject(old);
        }
    }
}

void MainFrame::OnSize(UINT type,int cx,int cy)
{
    CFrameWnd::OnSize(type,cx,cy);
    buffer_.DeleteObject();
    oldSide_.DeleteObject();
    fadeStart_=0;
    lastScreen_=-1;
    Invalidate(FALSE);
}

BOOL MainFrame::OnEraseBkgnd(CDC*) { return TRUE; }

int MainFrame::actionAt(CPoint point) const
{
    for (auto it=hits_.rbegin(); it!=hits_.rend(); ++it) {
        if (!it->rect.PtInRect(point)) continue;
        if (screen_.active() && it->action!=AcceptStep && it->action!=CancelStep &&
            !(it->action>=Choice && it->action<Choice+10)) return 0;
        if (slideStart_ && it->action>=ChooseFrom && it->action!=ToggleMap) continue;
        return it->action;
    }
    if (city_.bounds.PtInRect(point) && city_.zoomed()) return Pan;
    return 0;
}

void MainFrame::OnLButtonDown(UINT,CPoint point)
{
    pressed_=actionAt(point);
    lastPoint_=point;
    dragTick_=GetTickCount64();
    velocity_={};
    if (pressed_) {
        SetCapture();
        Invalidate(FALSE);
    }
    if (pressed_==Scrub) {
        resume_=running_;
        running_=false;
        scrub(point.x);
    }
}

void MainFrame::OnLButtonUp(UINT,CPoint point)
{
    const int action=pressed_;
    pressed_=0;
    if (GetCapture()==this) ReleaseCapture();
    if (action) Invalidate(FALSE);
    if (action==Scrub) {
        scrub(point.x);
        running_=resume_;
        if (running_) startTimer();
        return;
    }
    if (action==Pan) {
        if (GetTickCount64()-dragTick_<65 && std::abs(velocity_.x)+std::abs(velocity_.y)>.1) {
            city_.glide(velocity_.x*72,velocity_.y*72);
            startTimer();
        }
        return;
    }
    if (!action || action!=actionAt(point)) return;
    try {
        handle(action);
    } catch (const std::exception& e) {
        screen_.show("操作未完成",e.what());
    }
    hover_=0;
    Invalidate(FALSE);
}

void MainFrame::OnMouseMove(UINT flags,CPoint point)
{
    if (!tracking_) {
        TRACKMOUSEEVENT event{sizeof(TRACKMOUSEEVENT),TME_LEAVE,m_hWnd,0};
        tracking_=TrackMouseEvent(&event)!=FALSE;
    }
    if (!(flags&MK_LBUTTON)) pressed_=0;
    if (pressed_==Scrub) { scrub(point.x); return; }
    if (pressed_>=Marker && (flags&MK_LBUTTON) && city_.zoomed() &&
        (std::abs(point.x-lastPoint_.x)+std::abs(point.y-lastPoint_.y)>5)) {
        pressed_=Pan;
        hover_=0;
        SetCapture();
    }
    if (pressed_==Pan) {
        auto now=GetTickCount64();
        double ms=std::max(8.,double(now-dragTick_));
        double dx=(point.x-lastPoint_.x)/scale_, dy=(point.y-lastPoint_.y)/scale_;
        velocity_.x=std::clamp(.5*velocity_.x+.5*dx/ms,-1.5,1.5);
        velocity_.y=std::clamp(.5*velocity_.y+.5*dy/ms,-1.5,1.5);
        dragTick_=now;
        city_.move(dx,dy);
        lastPoint_=point;
        Invalidate(FALSE);
        return;
    }
    auto action=actionAt(point);
    if (hover_!=action) {
        hover_=action;
        Invalidate(FALSE);
    }
}

void MainFrame::OnMouseLeave()
{
    tracking_=false;
    hover_=0;
    Invalidate(FALSE);
}

BOOL MainFrame::OnMouseWheel(UINT,short delta,CPoint point)
{
    ScreenToClient(&point);
    if (point.x<pixel(rail*scale_)) return FALSE;
    if (city_.bounds.PtInRect(point)) {
        city_.advance(GetTickCount64());
        city_.zoomBy(std::pow(1.25,delta/120.),point);
        startTimer();
        return TRUE;
    }
    // 触控板的一小段位移可能分成多个滚轮消息。
    wheelDelta_+=delta;
    int ticks=wheelDelta_/WHEEL_DELTA;
    wheelDelta_%=WHEEL_DELTA;
    if (!ticks) return TRUE;
    if (screen_.active()) {
        if (!screen_.choosing()) return FALSE;
        screen_.scrollChoices(-2*ticks);
    } else if (page_==Stats) {
        handle(delta>0?PageBack:PageNext);
    } else if (panel_) {
        int last=std::max(0,int(matches_.size())-visibleRows_);
        topRow_=std::clamp(topRow_-2*ticks,0,last);
        cursor_=topRow_;
    } else if (page_==Browse) {
        if (delta>0 && firstLine_) handle(PageBack);
        if (delta<0 && firstLine_+pageSize<lines_.size()) handle(PageNext);
    } else if (page_==Plan && details_) {
        handle(delta>0?EarlierLegs:LaterLegs);
    } else if (page_==Map && !current_.patterns.empty()) {
        int last=static_cast<int>(current_.patterns[direction_].stops.size())-1;
        firstStop_=std::clamp(firstStop_-ticks,0,last);
    } else return FALSE;
    Invalidate(FALSE);
    return TRUE;
}

void MainFrame::OnFormFilter()
{
    screen_.filter();
}

BOOL MainFrame::PreTranslateMessage(MSG* msg)
{
    if (screen_.choosing() && msg->message==WM_KEYDOWN &&
        (msg->wParam==VK_UP || msg->wParam==VK_DOWN)) {
        screen_.moveChoice(msg->wParam==VK_UP?-1:1);
        return TRUE;
    }
    if (screen_.active() && msg->message==WM_KEYDOWN &&
        (msg->wParam==VK_RETURN || msg->wParam==VK_ESCAPE)) {
        if (!(HIWORD(msg->lParam)&KF_REPEAT)) screen_.finish(msg->wParam==VK_RETURN);
        return TRUE;
    }
    if (panel_ && msg->message==WM_KEYDOWN) {
        UINT key=static_cast<UINT>(msg->wParam);
        if (key==VK_ESCAPE) handle(Back);
        else if (key==VK_RETURN) {
            try { acceptRow(cursor_); }
            catch (const std::exception& e) { screen_.show("操作未完成",e.what()); }
        } else if ((key==VK_UP || key==VK_DOWN) && !matches_.empty()) {
            hover_=0;
            cursor_=std::clamp(cursor_+(key==VK_DOWN?1:-1),0,int(matches_.size())-1);
            topRow_=std::clamp(topRow_,std::max(0,cursor_-visibleRows_+1),cursor_);
        } else return CFrameWnd::PreTranslateMessage(msg);
        Invalidate(FALSE);
        return TRUE;
    }
    return CFrameWnd::PreTranslateMessage(msg);
}

void MainFrame::OnKeyDown(UINT key,UINT repeat,UINT flags)
{
    if (panel_) return;
    if (key==VK_ESCAPE && expanded_) expandMap(false);
    else if (key==VK_TAB && page_<=Browse && !(flags & KF_REPEAT)) expandMap(!expanded_);
    else if (page_==Plan && key==VK_ESCAPE) details_=false;
    else if (page_==Plan && key==VK_RETURN && !plans_.empty()) { expandMap(false); details_=true; }
    else if (page_==Map && key==VK_SPACE && !(flags & KF_REPEAT)) handle(Play);
    else if (page_==Plan && key==VK_DOWN && chosen_+1<plans_.size()) selectPlan(chosen_+1);
    else if (page_==Plan && key==VK_UP && chosen_>0) selectPlan(chosen_-1);
    else CFrameWnd::OnKeyDown(key,repeat,flags);
    Invalidate(FALSE);
}

BOOL MainFrame::OnSetCursor(CWnd* window,UINT hit,UINT message)
{
    CPoint where;
    GetCursorPos(&where);
    ScreenToClient(&where);
    int action=actionAt(where);
    if (window==this && hit==HTCLIENT && action) {
        ::SetCursor(::LoadCursor(nullptr,action==Pan?IDC_SIZEALL:IDC_HAND));
        return TRUE;
    }
    return CFrameWnd::OnSetCursor(window,hit,message);
}

void MainFrame::OnGetMinMaxInfo(MINMAXINFO* info)
{
    CFrameWnd::OnGetMinMaxInfo(info);
    info->ptMinTrackSize={996,654};
}

} // namespace smarttransit::desktop
