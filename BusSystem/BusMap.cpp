#include "Window.h"

QColor lineColor(int id) {
    static const QColor colors[] = {"#2563eb", "#07987d", "#eb6049", "#8957d6",
                                    "#df901b", "#118db8", "#d34b91", "#709634"};
    return colors[(id - 1) % 8];
}

// 只计算示意图坐标。先铺第一条线，再以已画出的换乘站为锚点展开其他线路。
// 这里的像素距离不参与路径规划，也不写入站点表。
static QMap<int, QPointF> placeStations(const Database& db) {
    QMap<int, QPointF> pos;
    const QPointF across(150, 0), down(0, 116);
    for (int id : db.lines.keys()) {
        for (const auto& stops : db.lines.find(id)->stops) {
            if (stops.empty()) continue;
            int first = -1, second = -1;
            for (int i = 0; i < stops.size(); ++i) {
                if (!pos.contains(stops[i].stationId)) continue;
                if (first == -1) first = i;
                else if (stops[i].stationId != stops[first].stationId) {
                    second = i;
                    break;
                }
            }

            QPointF start, step = across;
            if (first < 0) {
                first = 0;
                for (QPointF point : pos) start.setY(qMax(start.y(), point.y() + 148));
                // 独立环线按圆周布置，首尾共用一个点。
                int n = stops.size() - 1;
                if (n >= 3 && stops[0].stationId == stops[n].stationId) {
                    int radius = qMax(128, n * 26);
                    for (int j = 0; j < n; ++j)
                        pos[stops[j].stationId] = start + QPointF(radius, radius)
                            + QLineF::fromPolar(radius, 90.0 - 360.0 * j / n).p2();
                    continue;
                }
            } else {
                start = pos[stops[first].stationId];
                if (second >= 0) {
                    step = (pos[stops[second].stationId] - start) / (second - first);
                } else if (pos.values().contains(start + across) || pos.values().contains(start - across)) {
                    step = down;
                }
            }
            for (int i = 0; i < stops.size(); ++i) {
                int stop = stops[i].stationId;
                if (pos.contains(stop)) continue;
                QPointF point = start + (i - first) * step;
                // 没有地理坐标时，给相邻站名留出基本的阅读空间。
                for (auto it = pos.begin(); it != pos.end();) {
                    if (QLineF(point, it.value()).length() < 98) {
                        point += down;
                        it = pos.begin();
                    } else ++it;
                }
                pos[stop] = point;
            }
        }
    }
    return pos;
}

BusMap::BusMap(QWidget* parent) : QGraphicsView(parent) {
    setScene(new QGraphicsScene(this));
    setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    setDragMode(ScrollHandDrag);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setBackgroundBrush(QColor("#f3f6fa"));
    setTransformationAnchor(AnchorUnderMouse);
    setMouseTracking(true);

    auto* overlay = new QGridLayout(this);
    overlay->setContentsMargins(21, 18, 22, 19);
    auto* title = new QLabel("公交线网示意图");
    title->setObjectName("mapTitle");
    overlay->addWidget(title, 0, 0, Qt::AlignLeft | Qt::AlignTop);
    auto* legend = new QLabel("○  普通站      ◎  换乘站      ×  维护中");
    legend->setObjectName("mapTitle");
    overlay->addWidget(legend, 1, 0, Qt::AlignLeft | Qt::AlignBottom);
    auto* tools = new QFrame;
    tools->setObjectName("tools");
    auto* stack = new QVBoxLayout(tools);
    stack->setContentsMargins(4, 4, 4, 4);
    stack->setSpacing(0);
    auto* plus = new QPushButton("+");
    auto* minus = new QPushButton("−");
    auto* reset = new QPushButton("全图");
    for (auto* b : {plus, minus, reset}) stack->addWidget(b);
    reset->setObjectName("reset");
    overlay->addWidget(tools, 1, 1, Qt::AlignRight | Qt::AlignBottom);
    connect(plus, &QPushButton::clicked, this, [this] { setTransformationAnchor(AnchorViewCenter); zoom(1.35); });
    connect(minus, &QPushButton::clicked, this, [this] { setTransformationAnchor(AnchorViewCenter); zoom(1 / 1.35); });
    connect(reset, &QPushButton::clicked, this, &BusMap::fitMap);

    animation.setDuration(160);
    animation.setEasingCurve(QEasingCurve::OutCubic);
    connect(&animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        double factor = value.toDouble() / transform().m11();
        scale(factor, factor);
    });
}

void BusMap::fitMap() {
    animation.stop();
    QRectF area = scene()->itemsBoundingRect();
    if (area.isEmpty()) return;
    area.adjust(-42, -72, 82, 72);
    setSceneRect(area.adjusted(-area.width(), -area.height(), area.width(), area.height()));
    fitInView(area, Qt::KeepAspectRatio);
    if (transform().m11() > 1.4) setTransform(QTransform::fromScale(1.4, 1.4));
    centerOn(area.center());
    fitScale = transform().m11();
}

void BusMap::zoom(double factor) {
    double current = transform().m11();
    double target = animation.state() == QAbstractAnimation::Running ? animation.endValue().toDouble() : current;
    animation.stop();
    animation.setStartValue(current);
    animation.setEndValue(qBound(fitScale * 0.75, target * factor, qMax(2.5, fitScale * 4)));
    animation.start();
}

void BusMap::wheelEvent(QWheelEvent* event) {
    setTransformationAnchor(AnchorUnderMouse);
    zoom(event->angleDelta().y() > 0 ? 1.22 : 1 / 1.22);
    event->accept();
}

void BusMap::resizeEvent(QResizeEvent* event) {
    QGraphicsView::resizeEvent(event);
    fitMap();
}

void Window::simulate(int lineId, int direction) {
    if (simulation) {
        simulation->showNormal();
        simulation->raise();
        simulation->activateWindow();
        return;
    }
    // 发车时复制本次站序、站名和区间时间，后续改线不改变在途车辆。
    const Line& line = *lines.getLine(lineId);
    const auto stops = line.stops[direction];
    auto arrival = LineAPI::arrivalMinutes(stops);
    Route path;
    QStringList names;
    for (int i = 0; i < stops.size(); ++i) {
        int id = stops[i].stationId;
        path.stationIds.push_back(id);
        names << stationName(db, id) + (stations.getStation(id)->isOpen ? "" : "（通过）");
    }

    auto* dialog = new QDialog(this);
    simulation = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle("模拟行驶 · " + QString::fromStdString(line.lineNumber));
    dialog->resize(920, 600);
    auto* root = new QVBoxLayout(dialog);
    root->setContentsMargins(18, 15, 18, 18);
    root->setSpacing(14);
    auto* info = new QLabel;
    info->setObjectName("title");
    root->addWidget(info);
    auto* view = new BusMap;
    view->draw(db, path, lineId);
    root->addWidget(view, 1);
    auto* bus = view->scene()->addPixmap(windowIcon().pixmap(34, 34));
    bus->setOffset(-17, -17);
    bus->setFlag(QGraphicsItem::ItemIgnoresTransformations);
    bus->setZValue(5);

    auto* controls = new QHBoxLayout;
    auto* play = new QPushButton("暂停");
    play->setObjectName("primary");
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(0, arrival.back() * 60);   // 进度条单位为模拟秒
    controls->addWidget(play);
    controls->addWidget(slider, 1);
    controls->addWidget(new QLabel(QString("全程 %1 分钟   ·   60 倍速").arg(arrival.back())));
    root->addLayout(controls);

    // 先二分定位区间，再按已行驶时间在两个站点的图上坐标之间插值。
    auto update = [=](int seconds) {
        double minutes = seconds / 60.0;
        int i = LineAPI::sectionAt(arrival, minutes);
        double ratio = (minutes - arrival[i]) / (arrival[i + 1] - arrival[i]);
        QPointF a = view->stationPoint(stops[i].stationId);
        QPointF b = view->stationPoint(stops[i + 1].stationId);
        bus->setPos(a + (b - a) * ratio);
        QString section = names[i] + "  →  " + names[i + 1];
        if (seconds == slider->maximum()) section = "抵达终点  " + names.last();
        info->setText(QString("%1    ·    已行驶 %2 分 %3 秒").arg(section).arg(seconds / 60).arg(seconds % 60));
    };
    connect(slider, &QSlider::valueChanged, dialog, update);
    update(0);
    auto* timer = new QTimer(dialog);
    timer->setInterval(33);
    connect(timer, &QTimer::timeout, dialog, [=] {
        if (!slider->isSliderDown()) slider->setValue(slider->value() + 2);
        if (slider->value() == slider->maximum()) {
            timer->stop();
            play->setText("重播");
        }
    });
    connect(play, &QPushButton::clicked, dialog, [=] {
        if (timer->isActive()) {
            timer->stop();
            play->setText("继续");
        } else {
            if (slider->value() == slider->maximum()) slider->setValue(0);
            timer->start();
            play->setText("暂停");
        }
    });
    dialog->show();
    timer->start();
}

void BusMap::mousePressEvent(QMouseEvent* event) {
    pressed = event->pos();
    QGraphicsView::mousePressEvent(event);
}

void BusMap::mouseReleaseEvent(QMouseEvent* event) {
    QGraphicsView::mouseReleaseEvent(event);
    if (event->button() != Qt::LeftButton) return;
    if ((pressed - event->pos()).manhattanLength() >= QApplication::startDragDistance()) return;
    for (QGraphicsItem* item : items(event->pos())) {
        int id = item->data(0).toInt();
        if (id > 0) {
            if (stationClicked) stationClicked(id);
            return;
        }
    }
}

static void mapSign(QGraphicsScene* canvas, QPointF center, const QString& text, QColor color) {
    QFont font;
    font.setPixelSize(17);
    font.setBold(true);
    auto* name = canvas->addSimpleText(text, font);
    name->setBrush(Qt::white);
    name->setPos(center - name->boundingRect().center());
    name->setZValue(2);
    QPainterPath shape;
    shape.addRoundedRect(name->sceneBoundingRect().adjusted(-8,-3,8,3), 7, 7);
    canvas->addPath(shape, Qt::NoPen, color)->setZValue(1);
}

void BusMap::draw(const Database& db, const Route& route, int lineId, int stationId) {
    auto* canvas = scene();
    canvas->clear();
    pos = placeStations(db);
    if (pos.isEmpty()) {
        canvas->addSimpleText("添加线路后，这里会显示公交线网");
        fitMap();
        return;
    }
    bool selected = !route.stationIds.empty();
    QMap<int, QSet<int>> passing;
    QSet<int> sideLabels;
    auto stroke = [&](const QPainterPath& path, QColor color, int width) {
        canvas->addPath(path, QPen(Qt::white, width + 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        canvas->addPath(path, QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    };

    // 先画底图。正反两方向共用同一个站点坐标。
    for (int id : db.lines.keys()) {
        const Line& line = *db.lines.find(id);
        for (const auto& stops : line.stops) {
            if (stops.empty()) continue;
            QPainterPath path(pos[stops[0].stationId]);
            for (int i = 0; i < stops.size(); ++i) {
                passing[stops[i].stationId].insert(id);
                if (i == 0) continue;
                int a = stops[i - 1].stationId, b = stops[i].stationId;
                if (pos[a].y() != pos[b].y()) {
                    sideLabels.insert(a);
                    sideLabels.insert(b);
                }
                path.lineTo(pos[b]);
            }
            QColor color = line.isOpen ? lineColor(id) : QColor("#a5afbf");
            stroke(path, selected ? QColor("#d9e1ec") : color, selected ? 5 : 8);
        }
    }

    // 再把实际乘坐的区间逐段描亮，换车时切换颜色。
    int index = 0;
    for (const auto& ride : route.segments) {
        QPainterPath path(pos[ride.from]);
        int remaining = ride.stopCount;
        while (remaining > 0 && index + 1 < int(route.stationIds.size())) {
            int next = route.stationIds[++index];
            path.lineTo(pos[next]);
            if (db.stations.find(next)->isOpen) --remaining;
        }
        stroke(path, lineColor(ride.lineId), 9);
    }
    if (lineId) {
        QPainterPath path(pos[route.stationIds.front()]);
        for (int id : route.stationIds) path.lineTo(pos[id]);
        stroke(path, db.lines.find(lineId)->isOpen ? lineColor(lineId) : QColor("#8794ab"), 9);
    }

    // 两条线路共用起点时，将后一条线路的路号标在另一端。
    QSet<int> marked;
    if (!selected) {
        for (int id : db.lines.keys()) {
            const Line& line = *db.lines.find(id);
            const auto& s = line.stops[line.stops[0].empty() ? 1 : 0];
            int end = marked.contains(s[0].stationId) ? s.size() - 1 : 0;
            int stop = s[end].stationId;
            if (marked.contains(stop)) continue;
            marked.insert(stop);
            QPointF delta = pos[stop] - pos[s[end ? end - 1 : 1].stationId];
            QPointF offset = delta.x() < 0 ? QPointF(-51, 0) : QPointF(0, delta.y() < 0 ? -76 : 49);
            mapSign(canvas, pos[stop] + offset, QString::fromStdString(line.lineNumber),
                    line.isOpen ? lineColor(id) : QColor("#8794ab"));
        }
    }

    // 最后画站点和站名。图元只记 stationId，单击时原样传给查询页。
    for (int id : pos.keys()) {
        QPointF p = pos[id];
        bool transfer = passing[id].size() > 1;
        bool active = !selected || std::find(route.stationIds.begin(), route.stationIds.end(), id) != route.stationIds.end();
        bool begin = selected && id == route.stationIds.front();
        bool end = selected && id == route.stationIds.back();
        bool open = db.stations.find(id)->isOpen;
        QColor color = transfer ? QColor("#263958") : lineColor(*passing[id].begin());
        if (!active || !open) color = QColor("#afbbcc");
        if (id == stationId || begin || end) {
            color = id == stationId ? QColor("#205bee") : begin ? QColor("#078467") : QColor("#d84536");
            canvas->addEllipse(p.x() - 20, p.y() - 20, 40, 40, Qt::NoPen, QColor(color.red(),color.green(),color.blue(),40));
        }
        int r = transfer ? 10 : 7;
        auto* dot = canvas->addEllipse(p.x() - r, p.y() - r, 2*r, 2*r, QPen(color, 3), Qt::white);
        dot->setData(0, id);
        dot->setCursor(Qt::PointingHandCursor);
        if (transfer && open) canvas->addEllipse(p.x() - 4, p.y() - 4, 8, 8, Qt::NoPen, color);
        if (!open) {
            QPen cross(QColor("#79869b"), 2);
            canvas->addLine(QLineF(p - QPointF(4, 4), p + QPointF(4, 4)), cross);
            canvas->addLine(QLineF(p - QPointF(4,-4), p + QPointF(4,-4)), cross);
        }
        QFont font = this->font();
        font.setPixelSize(13);
        font.setBold(transfer || id == stationId);
        // 站名保持屏幕字号，缩小窗口后仍能阅读。
        auto* anchor = canvas->addRect(QRectF(), Qt::NoPen);
        anchor->setPos(p);
        anchor->setFlag(QGraphicsItem::ItemIgnoresTransformations);
        if (begin || end) {
            auto* badge = new QGraphicsEllipseItem(-11, -11, 22, 22, anchor);
            badge->setBrush(color);
            badge->setPen(QPen(Qt::white, 2));
            auto* text = new QGraphicsSimpleTextItem(begin ? "起" : "终", badge);
            text->setBrush(Qt::white);
            text->setPos(-text->boundingRect().center());
            badge->setData(0, id);
        }
        auto* name = canvas->addSimpleText(stationName(db, id), font);
        name->setParentItem(anchor);
        name->setBrush(active ? QColor("#243348") : QColor("#8796aa"));
        // 横向站名居中放在下方，换乘竖线或斜线的站名错开放在右上方。
        if (sideLabels.contains(id)) name->setPos(10, -28);
        else name->setPos(-name->boundingRect().width() / 2, 10);
        name->setData(0, id);
        name->setCursor(Qt::PointingHandCursor);
    }
    fitMap();
}
