#pragma once

#include "CityMap.h"

namespace smarttransit::desktop {

constexpr int rail = 82;
constexpr int bar = 70;
constexpr int pane = 398;

class MainFrame final : public CFrameWnd {
public:
    MainFrame(ISmartTransit& core, std::string file);
    void begin();

protected:
    afx_msg void OnPaint();
    afx_msg void OnClose();
    afx_msg BOOL OnEraseBkgnd(CDC*);
    afx_msg void OnLButtonDown(UINT, CPoint point);
    afx_msg void OnLButtonUp(UINT, CPoint point);
    afx_msg void OnMouseMove(UINT, CPoint point);
    afx_msg void OnMouseLeave();
    afx_msg BOOL OnMouseWheel(UINT, short delta, CPoint point);
    afx_msg void OnKeyDown(UINT key, UINT repeat, UINT flags);
    afx_msg BOOL OnSetCursor(CWnd* window, UINT hit, UINT message);
    afx_msg void OnTimer(UINT_PTR id);
    afx_msg void OnGetMinMaxInfo(MINMAXINFO* info);
    afx_msg void OnSize(UINT type, int cx, int cy);
    afx_msg void OnFilter();
    afx_msg void OnFormFilter();
    BOOL PreTranslateMessage(MSG* msg) override;
    DECLARE_MESSAGE_MAP()

private:
    enum Page { Plan, Map, Browse, Stats, Manage };
    enum Action {
        Navigation = 100, Account = 110, SignOut, ChooseFrom, ChooseTo, Swap, Time, Day,
        ToggleSchedule, Previous, Next, More, SelectLine, SelectPattern, SelectTrip, Play,
        Speed, Seek, End, LookupLine, LookupStation, PageBack, PageNext, ShowStorage,
        ZoomIn, ZoomOut, Fit, Pan, Scrub, EarlierStops, LaterStops, Schedule, EarlierLegs, LaterLegs,
        Back, StationCard, SetFrom, SetTo, EnterValue, ToggleMap, ClearSearch, AcceptStep, CancelStep,
        Choice = 160, Preference = 200, Order = 210, Group = 220, Run = 300, PickRoute = 400, OpenRoute = 410, BrowseLine = 500,
        RideLeg = 600, Stop = 1000, Marker = 100000
    };
    ISmartTransit& app_;
    std::string file_;
    DialogScreen screen_;
    ui::Session session_;
    Page page_ = Plan;
    NetworkStats stats_;
    std::vector<HitArea> hits_;
    std::vector<StationInfo> stations_;
    std::vector<LineInfo> lines_;
    static constexpr int pageSize = 9;
    std::size_t firstLine_ = 0;
    int menu_ = 1;
    int firstRecord_=0, recordCount_=0, recordsPerPage_=8;
    int day_ = 1;

    JourneyQuery query_;
    int seconds_ = 28800;
    bool scheduled_ = true;
    std::vector<Journey> plans_;
    std::size_t chosen_ = 0, firstLeg_ = 0;
    MapRoute itinerary_;

    LineInfo current_;
    std::size_t direction_ = 0;
    Response<RouteProfile> profile_;
    std::vector<TripInfo> trips_;
    std::size_t trip_ = 0;
    MapRoute route_;
    SimulationClock clock_;
    bool running_ = false, followStop_ = false;
    bool simulating_ = false;
    int speed_ = 15;
    int firstStop_ = 0;
    int stopCount_ = 1, previousStop_ = -1;
    int wheelDelta_=0;
    struct Scroll {
        int list=-1, target=0;
        double from=0, position=0;
        ULONGLONG start=0;
    } scroll_;
    double scrollPosition(int first);
    RecordOrder order_ = RecordOrder::Departure;

    CityMap city_;
    CBitmap buffer_;
    double scale_ = 1;
    CRect track_{0,0,0,0};
    CPoint lastPoint_;
    Point velocity_{};
    ULONGLONG dragTick_=0;
    int hover_ = 0, pressed_ = 0;
    bool resume_ = false, tracking_ = false;
    ULONGLONG lastTick_ = 0, transition_ = 0;
    int fraction_ = 0;
    double reveal_ = 1;
    int oldPage_ = 0, oldPreference_ = 0, oldOption_ = 0;
    bool timerOn_ = false, expanded_ = false;
    int side_ = pane, slideFrom_ = pane;
    ULONGLONG slideStart_ = 0, fadeStart_ = 0;
    int lastScreen_ = -1;
    CBitmap oldSide_;

    void refresh();
    void plan();
    void selectPlan(std::size_t index);
    void loadLine(LineId id, std::size_t direction = 0, int serviceDay = 0);
    void selectTrip(std::size_t index);
    void endSimulation();
    void seekTo(std::int64_t instant);
    void scrub(int pixelX);
    void animate();
    void startTimer();
    void expandMap(bool expand);
    void stepAnimations(ULONGLONG now);
    void paint(CDC& layer, CSize size, ULONGLONG now);
    bool beginSide(Canvas& c);
    void navigate(Page page);
    void handle(int action);
    void marker(std::size_t index);
    void jumpToStop(std::size_t index);
    int actionAt(CPoint point) const;
    // 侧栏一次只做一件事。0 为当前页面，其他值与打开侧栏的操作对应。
    struct Row { CString name, note; int index; };
    int panel_=0, stationRow_=0, topRow_=0, cursor_=0, visibleRows_=8;
    bool details_=false;
    std::vector<Row> rows_;
    std::vector<int> matches_, stationLines_;
    int browseIndex(int action) const;
    CEdit input_;
    CFont inputFont_;
    int fontSize_=0;
    CString panelTitle_, hint_, inputError_, stationSearch_;
    bool fromSearch_=false;
    bool editingValue_=false;
    void stationRows();
    void openPanel(int action);
    void closePanel();
    void acceptRow(int row);
    void drawPanel(Canvas& c);
    void editBox(Canvas& c, int y);
    void drawNav(Canvas& c);
    CString stationLabel(StationId id) const;

    void draw(Canvas& c);
    void drawPlan(Canvas& c);
    void drawRoute(Canvas& c);
    void drawBrowse(Canvas& c);
    void drawStats(Canvas& c);
    void drawManage(Canvas& c);
    void drawMap(Canvas& c, CRect rect, const MapRoute& route, const TripPosition* car=nullptr);
    void drawSteps(Canvas& c, const Journey& plan);
    void drawStops(Canvas& c, const TripPosition* car);
    void drawPlayback(Canvas& c, int x, int y, const TripPosition& car);
};

CString timeLabel(std::int64_t instant);
CString durationText(std::int64_t seconds);
CString metersText(std::int64_t meters);
CString weekday(int day);

} // namespace smarttransit::desktop
