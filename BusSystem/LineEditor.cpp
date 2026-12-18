#include "Window.h"

// 在窗口里编辑一条线路的副本，保存时再交给 LineAPI。
bool Window::editLine(QWidget* parent, int id) {
    if (db.stations.size() < 2) {
        QMessageBox::information(parent, "线路", "请先建立至少两个站点。");
        return false;
    }
    Line line;
    if (id) line = *lines.getLine(id);
    QDialog dialog(parent);
    dialog.setWindowTitle(id ? "修改线路" : "新增线路");
    dialog.resize(690, 565);
    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(20, 18, 20, 20);
    root->setSpacing(13);

    QLineEdit number(QString::fromStdString(line.lineNumber));
    number.setPlaceholderText("线路编号");
    QDoubleSpinBox fare;
    fare.setRange(0, 9999);
    fare.setSuffix(" 元");
    fare.setValue(id ? line.fare / 100.0 : 1);
    QTimeEdit first(id ? QTime(0, 0).addSecs(line.firstTime * 60) : QTime(6, 0));
    QTimeEdit last(id ? QTime(0, 0).addSecs(line.lastTime * 60) : QTime(22, 0));
    first.setDisplayFormat("HH:mm");
    last.setDisplayFormat("HH:mm");
    QCheckBox nextDay("次日");
    nextDay.setChecked(line.lastTime >= 1440);
    auto* info = new QHBoxLayout;
    info->addWidget(&number, 1);
    info->addWidget(new QLabel("票价"));
    info->addWidget(&fare);
    info->addWidget(new QLabel("首班"));
    info->addWidget(&first);
    info->addWidget(new QLabel("末班"));
    info->addWidget(&last);
    info->addWidget(&nextDay);
    root->addLayout(info);

    auto* top = new QHBoxLayout;
    QTabBar direction;
    direction.setDrawBase(false);
    direction.addTab("正向");
    direction.addTab("反向");
    top->addWidget(&direction);
    top->addStretch();
    QSpinBox interval;
    interval.setRange(0, 1440);
    interval.setSuffix(" 分钟");
    interval.setSpecialValueText("未设置");
    interval.setValue(line.interval);
    top->addWidget(new QLabel("发车间隔"));
    top->addWidget(&interval);
    QPushButton reverse("按正向生成反向");
    top->addWidget(&reverse);
    root->addLayout(top);

    QTableWidget table(0, 3);
    table.setHorizontalHeaderLabels({"站序", "停靠站点", "距上一站（分钟）"});
    table.setSelectionBehavior(QAbstractItemView::SelectRows);
    table.setSelectionMode(QAbstractItemView::SingleSelection);
    table.setEditTriggers(QAbstractItemView::NoEditTriggers);
    table.verticalHeader()->hide();
    table.verticalHeader()->setDefaultSectionSize(42);
    table.horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    table.setColumnWidth(0, 70);
    table.setColumnWidth(2, 165);
    table.setShowGrid(false);
    table.setAlternatingRowColors(true);
    root->addWidget(&table, 1);
    auto refreshStops = [&] {
        int d = direction.currentIndex();
        auto& list = line.stops[d];
        table.setRowCount(0);
        table.setRowCount(list.size());
        for (int i = 0; i < list.size(); ++i) {
            table.setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
            table.setItem(i, 1, new QTableWidgetItem(stationName(db, list[i].stationId)));
            if (i == 0) {
                table.setItem(i, 2, new QTableWidgetItem("起点"));
                continue;
            }
            auto* minutes = new QSpinBox;
            minutes->setRange(1, 99999);
            minutes->setValue(list[i].travelTime);
            table.setCellWidget(i, 2, minutes);
            connect(minutes, &QSpinBox::valueChanged, &dialog, [&, i, d](int value) {
                line.stops[d][i].travelTime = value;
            });
        }
    };
    connect(&direction, &QTabBar::currentChanged, &dialog, refreshStops);
    connect(&reverse, &QPushButton::clicked, &dialog, [&] {
        if (line.stops[0].empty()) {
            QMessageBox::information(&dialog, "生成反向", "请先设置正向站点。");
            return;
        }
        if (!line.stops[1].empty() && QMessageBox::question(&dialog, "生成反向",
            "重新生成将覆盖当前反向站序，是否继续？") != QMessageBox::Yes) return;
        line.stops[1] = LineAPI::reverseStops(line.stops[0]);
        direction.setCurrentIndex(1);
        refreshStops();
    });

    auto* addRow = new QHBoxLayout;
    QComboBox station;
    for (int stationId : stations.searchStations())
        station.addItem(stationName(db, stationId), stationId);
    station.setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
    QSpinBox time;
    time.setRange(1, 99999);
    time.setValue(3);
    time.setSuffix(" 分钟");
    time.setToolTip("与上一站之间的用时。插到最前面时，表示到原起点的用时。");
    QPushButton append("追加"), insert("插到选中站前"), remove("移除选中站");
    addRow->addWidget(&station, 1);
    addRow->addWidget(&time);
    addRow->addWidget(&append);
    addRow->addWidget(&insert);
    addRow->addWidget(&remove);
    root->addLayout(addRow);
    auto addStop = [&](bool atEnd) {
        auto& list = line.stops[direction.currentIndex()];
        int index = atEnd ? list.size() : table.currentRow();
        if (index < 0) return;
        int nextTime = 0;
        if (index > 0 && index < list.size()) {
            // 界面给出区间剩余用时，管理员可以直接改掉建议值。
            int remaining = list[index].travelTime - time.value();
            bool ok;
            nextTime = QInputDialog::getInt(&dialog, "拆分区间", "新站到下一站（分钟）",
                                            qMax(1, remaining), 1, 99999, 1, &ok);
            if (!ok) return;
        }
        LineAPI::insertStop(list, index, station.currentData().toInt(), time.value(), nextTime);
        refreshStops();
        table.selectRow(index);
    };
    connect(&append, &QPushButton::clicked, &dialog, [&] { addStop(true); });
    connect(&insert, &QPushButton::clicked, &dialog, [&] { addStop(false); });
    connect(&remove, &QPushButton::clicked, &dialog, [&] {
        auto& list = line.stops[direction.currentIndex()];
        LineAPI::eraseStop(list, table.currentRow());
        refreshStops();
    });

    auto* bottom = new QHBoxLayout;
    bottom->addWidget(new QLabel("首尾站相同即为环线。可直接修改表内的区间用时。"));
    bottom->addStretch();
    QPushButton cancel("取消"), save("保存线路");
    save.setObjectName("primary");
    bottom->addWidget(&cancel);
    bottom->addWidget(&save);
    root->addLayout(bottom);
    connect(&cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(&save, &QPushButton::clicked, &dialog, [&] {
        line.lineNumber = number.text().trimmed().toStdString();
        line.fare = qRound(fare.value() * 100);
        line.interval = interval.value();
        line.firstTime = first.time().msecsSinceStartOfDay() / 60000;
        line.lastTime = last.time().msecsSinceStartOfDay() / 60000 + (nextDay.isChecked() ? 1440 : 0);
        if (id ? lines.updateLine(id, line) : lines.addLine(line) > 0) dialog.accept();
        else QMessageBox::warning(&dialog, "无法保存",
            "请检查线路编号是否唯一、首末班时间是否正确。每个启用的方向至少要有两个不同站点，已有记录的方向不能清空。");
    });
    refreshStops();
    return dialog.exec() == QDialog::Accepted;
}
