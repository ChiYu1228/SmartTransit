#include "Window.h"
#include <QPasswordDigestor>

QString timeText(int minutes) {
    return (minutes >= 1440 ? "次日 " : "") +
           QTime(0, 0).addSecs(minutes % 1440 * 60).toString("HH:mm");
}

QString fareText(int cents) {
    return QString::number(cents / 100.0, 'f', cents % 100 ? 2 : 0) + " 元";
}

QString stationName(const Database& db, int id) {
    const Station* s = db.stations.find(id);
    if (!s) return {};
    QString name = QString::fromStdString(s->name);
    for (int other : db.stations.keys()) {
        if (other != id && db.stations.find(other)->name == s->name)
            return name + " · " + QString::number(id);
    }
    return name;
}

static QLabel* label(const QString& text, const QString& style = {}) {
    auto* result = new QLabel(text);
    result->setTextFormat(Qt::PlainText);
    result->setObjectName(style);
    result->setWordWrap(true);
    return result;
}

// 输入框展示名称，真正传给 API 的是每个选项附带的主键。
static QComboBox* chooser(const QString& hint) {
    auto* box = new QComboBox;
    box->setEditable(true);
    box->setInsertPolicy(QComboBox::NoInsert);
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    box->lineEdit()->setPlaceholderText(hint);
    box->completer()->setFilterMode(Qt::MatchContains);
    box->completer()->setCompletionMode(QCompleter::PopupCompletion);
    return box;
}

static QIcon busIcon() {
    QPixmap image(80, 80);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor("#215FED"));
    p.drawRoundedRect(0, 0, 80, 80, 22, 22);
    p.setBrush(Qt::white);
    p.drawRoundedRect(17, 13, 46, 49, 10, 10);
    p.drawRoundedRect(22, 57, 8, 11, 3, 3);
    p.drawRoundedRect(50, 57, 8, 11, 3, 3);
    p.setBrush(QColor("#215FED"));
    p.drawRoundedRect(23, 22, 34, 20, 4, 4);
    p.drawEllipse(QPoint(27, 52), 4, 4);
    p.drawEllipse(QPoint(53, 52), 4, 4);
    return QIcon(image);
}

Window::Window(Database& database)
    : db(database), stations(db), lines(db), records(db), users(db) {
    setWindowTitle("公交出行");
    setWindowIcon(busIcon());
    setObjectName("window");
    resize(1220, 770);
    setMinimumSize(860, 560);
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* header = new QFrame;
    header->setObjectName("header");
    auto* bar = new QHBoxLayout(header);
    bar->setContentsMargins(24, 0, 22, 0);
    bar->setSpacing(12);
    auto* logo = new QLabel;
    logo->setPixmap(windowIcon().pixmap(36, 36));
    bar->addWidget(logo);
    bar->addWidget(label("公交出行", "brand"));
    bar->addSpacing(22);
    tabs = new QTabBar;
    tabs->setDrawBase(false);
    for (QString name : {"路线规划", "线路查询", "站点查询"}) tabs->addTab(name);
    bar->addWidget(tabs);
    bar->addStretch();
    totals = label("", "muted");
    totals->setWordWrap(false);
    bar->addWidget(totals);
    admin = new QPushButton("数据管理");
    admin->hide();
    account = new QPushButton("登录");
    bar->addWidget(admin);
    bar->addWidget(account);
    root->addWidget(header);

    auto* content = new QHBoxLayout;
    content->setSpacing(0);
    root->addLayout(content, 1);
    auto* side = new QFrame;
    side->setObjectName("side");
    side->setFixedWidth(354);
    auto* panel = new QVBoxLayout(side);
    panel->setContentsMargins(21, 23, 21, 12);
    panel->setSpacing(16);
    content->addWidget(side);

    // 路线规划和单项查询共用下方的结果区。
    planner = new QWidget;
    auto* input = new QVBoxLayout(planner);
    input->setContentsMargins(0, 0, 0, 0);
    input->setSpacing(14);
    auto* fields = new QFrame;
    fields->setObjectName("fields");
    auto* pair = new QGridLayout(fields);
    pair->setContentsMargins(14, 4, 10, 4);
    pair->setVerticalSpacing(0);
    from = chooser("输入起点站");
    to = chooser("输入终点站");
    pair->addWidget(label("●", "green"), 0, 0);
    pair->addWidget(from, 0, 1);
    pair->addWidget(label("●", "red"), 2, 0);
    pair->addWidget(to, 2, 1);
    auto* rule = new QFrame;
    rule->setObjectName("rule");
    rule->setFixedHeight(1);
    pair->addWidget(rule, 1, 1);
    auto* swap = new QPushButton("⇅");
    swap->setObjectName("swap");
    swap->setToolTip("交换起点和终点");
    pair->addWidget(swap, 0, 2, 3, 1);
    pair->setColumnStretch(1, 1);
    input->addWidget(fields);

    strategies = new QButtonGroup(this);
    auto* options = new QHBoxLayout;
    options->setSpacing(4);
    auto option = [&](QString title, Strategy strategy) {
        auto* button = new QPushButton(title);
        button->setCheckable(true);
        button->setObjectName("strategy");
        strategies->addButton(button, static_cast<int>(strategy));
        options->addWidget(button, 1);
    };
    option("推荐", Strategy::Recommended);
    strategies->buttons().first()->setToolTip("综合比较乘车用时、换乘次数和票价");
    option("时间短", Strategy::MinTime);
    option("少换乘", Strategy::MinTransfers);
    option("少站点", Strategy::MinStops);
    option("低票价", Strategy::MinFare);
    strategies->buttons().first()->setChecked(true);
    input->addLayout(options);
    auto* go = new QPushButton("查询路线");
    go->setObjectName("primary");
    go->setMinimumHeight(42);
    input->addWidget(go);
    panel->addWidget(planner);
    search = chooser("");
    panel->addWidget(search);
    details = new QScrollArea;
    details->setWidgetResizable(true);
    details->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    panel->addWidget(details, 1);

    map = new BusMap;
    content->addWidget(map, 1);
    connect(tabs, &QTabBar::currentChanged, this, &Window::changePage);
    connect(account, &QPushButton::clicked, this, &Window::login);
    connect(admin, &QPushButton::clicked, this, &Window::manage);
    connect(go, &QPushButton::clicked, this, &Window::plan);
    connect(to->lineEdit(), &QLineEdit::returnPressed, this, &Window::plan);
    connect(swap, &QPushButton::clicked, this, [this] {
        QString old = from->currentText();
        from->setCurrentIndex(from->findText(to->currentText()));
        to->setCurrentIndex(to->findText(old));
        if (from->currentIndex() >= 0 && to->currentIndex() >= 0) plan();
    });
    connect(strategies, &QButtonGroup::idClicked, this, [this] {
        if (!from->currentText().isEmpty() && !to->currentText().isEmpty()) plan();
    });
    connect(search, &QComboBox::activated, this, [this](int index) {
        selectItem(tabs->currentIndex(), search->itemData(index).toInt());
    });
    connect(search->lineEdit(), &QLineEdit::returnPressed, this, [this] {
        int index = search->findText(search->currentText().trimmed());
        if (index >= 0) selectItem(tabs->currentIndex(), search->itemData(index).toInt());
    });
    map->stationClicked = [this](int id) { selectItem(2, id); };
    refresh();
}

QVBoxLayout* Window::clearDetails() {
    if (details->widget()) details->takeWidget()->deleteLater();
    auto* body = new QWidget;
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 4, 4, 12);
    layout->setSpacing(10);
    layout->setAlignment(Qt::AlignTop);
    details->setWidget(body);
    details->verticalScrollBar()->setValue(0);
    return layout;
}

void Window::refresh() {
    totals->setText(QString("%1 条线路   ·   %2 个站点").arg(db.lines.size()).arg(db.stations.size()));
    int a = from->currentData().toInt(), b = to->currentData().toInt();
    from->clear();
    to->clear();
    for (int id : stations.searchStations()) {
        if (!stations.getStation(id)->isOpen) continue;
        QString name = stationName(db, id);
        from->addItem(name, id);
        to->addItem(name, id);
    }
    from->setCurrentIndex(from->findData(a));
    to->setCurrentIndex(to->findData(b));
    changePage(tabs->currentIndex());
}

static QLabel* lineBadge(const Line& line, int id) {
    auto* badge = label(QString::fromStdString(line.lineNumber));
    badge->setAlignment(Qt::AlignCenter);
    badge->setWordWrap(false);
    badge->setFixedWidth(qBound(58, badge->fontMetrics().horizontalAdvance(badge->text()) + 22, 110));
    const QString color = line.isOpen ? lineColor(id).name() : "#8995a8";
    badge->setStyleSheet("background:" + color + ";color:white;font-weight:bold;"
                         "border-radius:6px;padding:4px 7px;");
    return badge;
}

static QString endpoints(const Database& db, const SeqList<LineStop>& stops) {
    return stationName(db, stops[0].stationId) + "  →  " +
           stationName(db, stops[stops.size() - 1].stationId);
}

void Window::lineRow(QVBoxLayout* layout, int id) {
    const Line& line = *lines.getLine(id);
    int d = line.stops[0].empty() ? 1 : 0;
    auto* button = new QPushButton;
    button->setObjectName("row");
    button->setMinimumHeight(60);
    auto* row = new QHBoxLayout(button);
    row->setContentsMargins(4, 7, 6, 7);
    row->setSpacing(13);
    row->addWidget(lineBadge(line, id), 0, Qt::AlignVCenter);
    auto* info = new QVBoxLayout;
    info->setSpacing(3);
    QString desc = endpoints(db, line.stops[d]);
    if (line.isLoop(d)) desc = stationName(db, line.stops[d][0].stationId) + " 环线";
    info->addWidget(label(desc, "rowTitle"));
    QString hours = timeText(line.firstTime) + " – " + timeText(line.lastTime);
    info->addWidget(label(line.isOpen ? hours + "     " + fareText(line.fare) : "暂停运营", "muted"));
    row->addLayout(info, 1);
    row->addWidget(label("›", "chevron"));
    layout->addWidget(button);
    connect(button, &QPushButton::clicked, this, [this, id] { selectItem(1, id); });
}

void Window::changePage(int page) {
    planner->setVisible(page == 0);
    search->setVisible(page != 0);
    search->clear();
    map->draw(db);
    auto* body = clearDetails();
    if (page == 2) {
        search->lineEdit()->setPlaceholderText("输入站名查找站点");
        body->addWidget(label("全部站点", "title"));
        for (int id : stations.searchStations()) {
            QString name = stationName(db, id);
            search->addItem(name, id);
            if (!stations.getStation(id)->isOpen) name += "  ·  维护中";
            auto* button = new QPushButton(name);
            button->setObjectName("station");
            body->addWidget(button);
            connect(button, &QPushButton::clicked, this, [this, id] { selectItem(2, id); });
        }
    } else {
        search->lineEdit()->setPlaceholderText("输入线路编号");
        body->addWidget(label("全部线路", "title"));
        for (int id : lines.searchLines()) {
            search->addItem(QString::fromStdString(lines.getLine(id)->lineNumber), id);
            lineRow(body, id);
        }
    }
    search->setCurrentIndex(-1);
    if (search->count() == 0)
        body->addWidget(label("暂无数据。请登录管理员账号，添加站点和线路或导入备份。", "muted"));
}

void Window::selectItem(int page, int id) {
    if (!id) return;
    tabs->setCurrentIndex(page);
    search->setCurrentIndex(search->findData(id));
    if (page == 1) showLine(id, lines.getLine(id)->stops[0].empty() ? 1 : 0);
    else showStation(id);
}

void Window::showLine(int id, int direction) {
    const Line& line = *lines.getLine(id);
    const auto& stops = line.stops[direction];
    auto* body = clearDetails();
    auto* top = new QHBoxLayout;
    top->addWidget(lineBadge(line, id));
    top->addStretch();
    if (line.isOpen) {
        auto* play = new QPushButton("模拟行驶");
        play->setObjectName("primary");
        top->addWidget(play);
        connect(play, &QPushButton::clicked, this, [this, id, direction] { simulate(id, direction); });
    }
    if (!line.stops[1 - direction].empty()) {
        auto* reverse = new QPushButton("换向");
        top->addWidget(reverse);
        connect(reverse, &QPushButton::clicked, this,
                [this, id, direction] { showLine(id, 1 - direction); });
    }
    body->addLayout(top);
    body->addWidget(label(endpoints(db, stops), "title"));
    QString hours = timeText(line.firstTime) + " – " + timeText(line.lastTime);
    body->addWidget(label((line.isOpen ? hours : "暂停运营") + "     " + fareText(line.fare), "muted"));
    if (line.isOpen && line.lastTime >= 23 * 60)
        body->addWidget(label("夜间运营，末班车 " + timeText(line.lastTime) + " 发车。", "subtitle"));
    int peak = records.peakHour(id);
    if (line.isOpen && peak >= 0)
        body->addWidget(label(QString("按运行记录，%1 时段客流最多，可错峰出行。").arg(peak), "muted"));
    // 时刻表仅供查看，不把等待时间混入静态最短路。
    auto arrival = LineAPI::arrivalMinutes(stops);
    QTimeEdit* clock = nullptr;
    if (line.isOpen && line.interval > 0) {
        auto* timeRow = new QHBoxLayout;
        clock = new QTimeEdit(QTime::currentTime());
        clock->setDisplayFormat("HH:mm");
        timeRow->addWidget(label("查询时刻", "muted"));
        timeRow->addWidget(clock);
        timeRow->addWidget(label(QString("每 %1 分钟").arg(line.interval), "muted"));
        timeRow->addStretch();
        timeRow->addWidget(label("预计到站", "muted"));
        body->addLayout(timeRow);
    }
    Route path;
    for (int i = 0; i < stops.size(); ++i) {
        int stationId = stops[i].stationId;
        path.stationIds.push_back(stationId);
        QString name = stationName(db, stationId);
        if (!stations.getStation(stationId)->isOpen) name += "  ·  不停靠";
        auto* row = new QHBoxLayout;
        auto* stop = new QPushButton(QString("%1    %2").arg(i + 1).arg(name));
        stop->setObjectName("station");
        row->addWidget(stop, 1);
        row->addWidget(label(i == 0 ? "起点" : QString("+%1 分").arg(stops[i].travelTime), "muted"));
        if (clock) {
            auto* estimate = label("—", "subtitle");
            estimate->setMinimumWidth(64);
            estimate->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            row->addWidget(estimate);
            if (stations.getStation(stationId)->isOpen) {
                auto update = [this, id, estimate, offset = arrival[i]](QTime value) {
                    int now = value.hour() * 60 + value.minute();
                    estimate->setText(timeText(lines.getLine(id)->nextArrival(offset, now)));
                };
                connect(clock, &QTimeEdit::timeChanged, estimate, update);
                update(clock->time());
            }
        }
        body->addLayout(row);
        connect(stop, &QPushButton::clicked, this, [this, stationId] { selectItem(2, stationId); });
    }
    map->draw(db, path, id);
}

void Window::showStation(int id) {
    auto* body = clearDetails();
    body->addWidget(label(stationName(db, id), "heading"));
    if (stations.getStation(id)->isOpen) {
        auto* actions = new QHBoxLayout;
        auto* start = new QPushButton("设为起点");
        auto* end = new QPushButton("设为终点");
        actions->addWidget(start);
        actions->addWidget(end);
        body->addLayout(actions);
        connect(start, &QPushButton::clicked, this, [this, id] {
            from->setCurrentIndex(from->findData(id));
            tabs->setCurrentIndex(0);
            if (to->currentIndex() >= 0) plan();
        });
        connect(end, &QPushButton::clicked, this, [this, id] {
            to->setCurrentIndex(to->findData(id));
            tabs->setCurrentIndex(0);
            if (from->currentIndex() >= 0) plan();
        });
    } else body->addWidget(label("维护中，车辆通过但不停靠。", "red"));
    body->addSpacing(8);
    body->addWidget(label("途经线路", "title"));
    auto passing = lines.linesAt(id);
    if (passing.empty()) body->addWidget(label("暂无线路经过该站。", "muted"));
    for (int lineId : passing) lineRow(body, lineId);
    map->draw(db, {}, 0, id);
}

void Window::plan() {
    int a = from->findText(from->currentText().trimmed());
    int b = to->findText(to->currentText().trimmed());
    auto* body = clearDetails();
    if (a < 0 || b < 0) {
        body->addWidget(label("请从列表中选择起点站和终点站。", "muted"));
        map->draw(db);
        return;
    }
    from->setCurrentIndex(a);
    to->setCurrentIndex(b);
    Strategy strategy = static_cast<Strategy>(strategies->checkedId());
    Route route = lines.findRoute(from->currentData().toInt(), to->currentData().toInt(), strategy);
    map->draw(db, route);
    if (route.cost < 0 || route.segments.empty()) {
        body->addWidget(label(route.cost < 0 ? "这两个站点之间暂无可乘线路。" : "起终点相同，无需乘车。"));
        return;
    }
    auto* summary = new QHBoxLayout;
    summary->addWidget(label(QString("%1 分钟").arg(route.travelTime), "heading"));
    summary->addStretch();
    auto* back = new QPushButton("查看全网");
    summary->addWidget(back);
    connect(back, &QPushButton::clicked, this, [this] { changePage(0); });
    body->addLayout(summary);
    QString change = route.transfers ? QString("换乘 %1 次").arg(route.transfers) : "直达";
    body->addWidget(label(QString("%1 站    ·    %2    ·    %3").arg(route.stopCount)
                          .arg(change, fareText(route.fare)), "subtitle"));
    body->addSpacing(6);
    // 乘车段由 LineAPI 合并。界面只将编号翻译成站名和线路名。
    bool first = true;
    for (const RideSegment& ride : route.segments) {
        const Line& line = *lines.getLine(ride.lineId);
        auto* stop = new QHBoxLayout;
        stop->addWidget(label(stationName(db, ride.from), "title"));
        stop->addWidget(label(first ? "上车" : "换乘", "muted"));
        stop->addStretch();
        body->addLayout(stop);
        auto* row = new QHBoxLayout;
        row->addWidget(lineBadge(line, ride.lineId));
        const auto& stops = line.stops[ride.direction];
        QString direction = "往" + stationName(db, stops[stops.size()-1].stationId);
        if (line.isLoop(ride.direction)) direction = ride.direction ? "反向环线" : "正向环线";
        row->addWidget(label(QString("%1  ·  %2 站  ·  %3 分钟").arg(direction)
                             .arg(ride.stopCount).arg(ride.travelTime), "subtitle"), 1);
        body->addLayout(row);
        first = false;
    }
    body->addWidget(label(stationName(db, route.stationIds.back()) + "  下车", "title"));
    body->addWidget(label("仅计算乘车时间，不含等车时间。", "muted"));
}

void Window::logout() {
    role = -1;
    account->setText("登录");
    admin->hide();
}

void Window::login() {
    if (role >= 0) {
        logout();
        return;
    }
    // 第一位用户自行设置管理员。以后注册的账号只能是乘客。
    bool initial = db.users.size() == 0;
    QDialog dialog(this);
    dialog.setWindowTitle(initial ? "创建管理员" : "账号登录");
    dialog.setMinimumWidth(360);
    auto* form = new QFormLayout(&dialog);
    form->setContentsMargins(24, 24, 24, 24);
    form->setSpacing(14);
    form->addRow(label(initial ? "首次使用，请设置管理员账号" : "登录公交出行", "title"));
    QLineEdit name, password;
    password.setEchoMode(QLineEdit::Password);
    form->addRow("账号", &name);
    form->addRow("密码", &password);
    QCheckBox signUp("注册为乘客");
    if (!initial) form->addRow(&signUp);
    auto* submit = new QPushButton(initial ? "创建并登录" : "登录");
    submit->setObjectName("primary");
    submit->setDefault(true);
    form->addRow(submit);
    connect(&signUp, &QCheckBox::toggled, &dialog, [submit](bool checked) {
        submit->setText(checked ? "注册并登录" : "登录");
    });
    connect(submit, &QPushButton::clicked, &dialog, [&] {
        auto username = name.text().trimmed().toStdString();
        if (username.empty() || password.text().isEmpty()) {
            QMessageBox::information(&dialog, "账号", "请填写账号和密码。");
            return;
        }
        bool create = initial || signUp.isChecked();
        const User* user = db.users.find(username);
        // 每个账号单独生成盐值，和摘要一起写入原有的 passwordHash 字段。
        QByteArray salt = QUuid::createUuid().toRfc4122().toHex();
        if (!create && user) salt = QByteArray::fromStdString(user->passwordHash).split(':').first();
        QByteArray digest = QPasswordDigestor::deriveKeyPbkdf2(
            QCryptographicHash::Sha256, password.text().toUtf8(), salt, 600000, 32);
        auto hash = (salt + ':' + digest.toHex()).toStdString();
        if (create && !users.addUser(username, {hash, initial ? 1 : 0})) {
            QMessageBox::information(&dialog, "注册失败", "该账号已经存在。");
            return;
        }
        role = users.login(username, hash);
        if (role < 0) {
            QMessageBox::warning(&dialog, "登录失败", "账号或密码不正确。");
            return;
        }
        if (db.saveFailed) QMessageBox::warning(&dialog, "保存失败", "本次更改尚未写入 bus.txt。");
        account->setText(role == 1 ? "管理员 · 退出" : "乘客 · 退出");
        admin->setVisible(role == 1);
        dialog.accept();
    });
    dialog.exec();
}
