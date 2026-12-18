#include "Window.h"

// 每根柱子对应实际发车时间的一个小时，深色标出最大值。
static QPixmap hourlyChart(const std::vector<int>& counts) {
    QPixmap plot(840, 118);
    plot.fill(Qt::white);
    QPainter painter(&plot);
    painter.setPen(QColor("#536781"));
    painter.drawText(2, 16, "分时客流（人次）");
    int peak = *std::max_element(counts.begin(), counts.end());
    for (int h = 0; h < 24; ++h) {
        int x = h * 35;
        int height = peak ? qRound(counts[h] * 52.0 / peak) : 0;
        painter.setPen(QColor("#75839b"));
        painter.drawText(x, 96, 35, 20, Qt::AlignCenter, QString::number(h));
        if (counts[h] == 0) continue;
        painter.fillRect(x + 8, 92 - height, 19, height, counts[h] == peak ? QColor("#215fed") : QColor("#93b7f8"));
        painter.setPen(QColor("#233952"));
        painter.drawText(x, 72 - height, 35, 20, Qt::AlignCenter, QString::number(counts[h]));
    }
    return plot;
}

// 三张管理列表共用同一个表格。排序后通过首列主键找数据，不把行号当编号。
void Window::manage() {
    if (role != 1) return;
    QDialog dialog(this);
    dialog.setWindowTitle("公交数据管理");
    dialog.resize(940, 600);
    auto* root = new QVBoxLayout(&dialog);
    root->setContentsMargins(22, 15, 22, 18);
    root->setSpacing(15);
    QTabBar pages;
    pages.setDrawBase(false);
    pages.addTab("站点");
    pages.addTab("线路");
    pages.addTab("运行记录");
    QPushButton backup("导出备份"), restore("导入恢复");
    auto* header = new QHBoxLayout;
    header->addWidget(&pages);
    header->addStretch();
    header->addWidget(&backup);
    header->addWidget(&restore);
    root->addLayout(header);

    QLineEdit query;
    query.setClearButtonEnabled(true);
    query.setPlaceholderText("搜索当前表");
    QComboBox lineFilter, order;
    order.addItems({"原始顺序", "客流从多到少", "延误从高到低", "实际发车从早到晚"});
    QPushButton add("新增"), edit("编辑"), toggle("暂停"), remove("删除"), preview("停运影响");
    add.setObjectName("primary");
    remove.setObjectName("danger");
    auto* actions = new QHBoxLayout;
    actions->addWidget(&query, 1);
    actions->addWidget(&lineFilter, 1);
    actions->addWidget(&order);
    actions->addWidget(&preview);
    for (auto* button : {&add, &edit, &toggle, &remove}) actions->addWidget(button);
    root->addLayout(actions);

    QTableWidget table;
    table.setShowGrid(false);
    table.setAlternatingRowColors(true);
    table.setSelectionBehavior(QAbstractItemView::SelectRows);
    table.setSelectionMode(QAbstractItemView::SingleSelection);
    table.setEditTriggers(QAbstractItemView::NoEditTriggers);
    table.verticalHeader()->hide();
    table.verticalHeader()->setDefaultSectionSize(42);
    table.horizontalHeader()->setMinimumSectionSize(88);
    table.horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    root->addWidget(&table, 1);
    QLabel chart;
    chart.setAlignment(Qt::AlignCenter);
    root->addWidget(&chart);
    QLabel summary;
    summary.setObjectName("subtitle");
    root->addWidget(&summary);

    auto selectedId = [&] {
        int row = table.currentRow();
        return row < 0 || table.isRowHidden(row) ? 0 : table.item(row, 0)->text().toInt();
    };
    auto updateButtons = [&] {
        int id = selectedId(), page = pages.currentIndex();
        edit.setEnabled(id != 0);
        remove.setEnabled(id != 0);
        toggle.setVisible(page != 2);
        toggle.setEnabled(id != 0);
        preview.setVisible(page == 1);
        preview.setEnabled(page == 1 && id != 0 && lines.getLine(id)->isOpen);
        if (page == 0) toggle.setText(id && !stations.getStation(id)->isOpen ? "恢复开放" : "临时关闭");
        if (page == 1) toggle.setText(id && !lines.getLine(id)->isOpen ? "恢复运营" : "暂停运营");
    };
    auto filter = [&] {
        int count = 0, passengers = 0;
        for (int r = 0; r < table.rowCount(); ++r) {
            bool match = false;
            for (int c = 0; c < table.columnCount(); ++c) {
                if (table.item(r, c)->text().contains(query.text().trimmed(), Qt::CaseInsensitive))
                    match = true;
            }
            table.setRowHidden(r, !match);
            if (!match) continue;
            ++count;
            if (pages.currentIndex() == 2) passengers += table.item(r, 7)->text().toInt();
        }
        QString text = QString("共 %1 个站点    ·    %2 条线路    ·    当前显示 %3 项")
            .arg(db.stations.size()).arg(db.lines.size()).arg(count);
        if (pages.currentIndex() == 1)
            text += QString("    ·    连通分量 %1 个（忽略方向，含孤立站）").arg(lines.componentCount());
        if (pages.currentIndex() == 2) text += QString("    ·    客流 %1 人次").arg(passengers);
        summary.setText(text);
        updateButtons();
    };
    auto append = [&](const QVariantList& values) {
        int row = table.rowCount();
        table.insertRow(row);
        for (int col = 0; col < values.size(); ++col) {
            auto* item = new QTableWidgetItem;
            // 保留数值类型，让客流、延误和编号按数值大小排序。
            item->setData(Qt::DisplayRole, values[col]);
            item->setTextAlignment(Qt::AlignCenter);
            table.setItem(row, col, item);
        }
    };
    auto reload = [&] {
        QSignalBlocker block(table);
        table.setSortingEnabled(false);
        table.setRowCount(0);
        int page = pages.currentIndex();
        query.setVisible(page != 2);
        lineFilter.setVisible(page == 2);
        order.setVisible(page == 2);
        chart.setVisible(page == 2);
        if (page == 0) {
            table.setColumnCount(4);
            table.setHorizontalHeaderLabels({"编号", "站名", "状态", "途经线路"});
            for (int id : stations.searchStations()) {
                QStringList names;
                for (int line : lines.linesAt(id))
                    names << QString::fromStdString(lines.getLine(line)->lineNumber);
                const Station& s = *stations.getStation(id);
                append({id, QString::fromStdString(s.name), s.isOpen ? "开放" : "维护中", names.join("、")});
            }
        } else if (page == 1) {
            table.setColumnCount(8);
            table.setHorizontalHeaderLabels({"编号", "线路", "起点", "终点", "首班", "末班", "票价（元）", "状态"});
            for (int id : lines.searchLines()) {
                const Line& line = *lines.getLine(id);
                const auto& list = line.stops[line.stops[0].empty() ? 1 : 0];
                append({id, QString::fromStdString(line.lineNumber), stationName(db, list[0].stationId),
                        stationName(db, list[list.size()-1].stationId), timeText(line.firstTime),
                        timeText(line.lastTime), line.fare / 100.0, line.isOpen ? "运营" : "停运"});
            }
        } else {
            table.setColumnCount(8);
            table.setHorizontalHeaderLabels({"编号", "线路", "方向", "日期", "计划发车", "实际发车", "晚点（分）", "客流（人）"});
            int lineId = lineFilter.currentData().toInt();
            auto sort = static_cast<RecordOrder>(order.currentIndex());
            for (const auto& r : records.listRecords(lineId, sort)) {
                auto number = QString::fromStdString(lines.getLine(r.lineId)->lineNumber);
                append({r.recordId, number, r.direction == 0 ? "正向" : "反向", r.date,
                        timeText(r.scheduledTime), timeText(r.actualTime), r.delay(), r.passengerCount});
            }
            chart.setPixmap(hourlyChart(records.hourlyPassengers(lineId)));
        }
        // 运行记录保持 API 归并排序后的顺序，避免 Qt 二次排序。
        if (page != 2) {
            table.setSortingEnabled(true);
            table.sortItems(0, Qt::AscendingOrder);
        }
        filter();
    };
    auto changed = [&] {
        reload();
        if (db.saveFailed) QMessageBox::warning(&dialog, "保存失败", "数据已修改，尚未写入 bus.txt。请导出备份。");
    };
    connect(&table, &QTableWidget::itemSelectionChanged, &dialog, updateButtons);
    connect(&query, &QLineEdit::textChanged, &dialog, filter);
    connect(&lineFilter, &QComboBox::currentIndexChanged, &dialog, reload);
    connect(&order, &QComboBox::currentIndexChanged, &dialog, reload);
    connect(&preview, &QPushButton::clicked, &dialog, [&] { previewClosure(&dialog, selectedId()); });
    connect(&pages, &QTabBar::currentChanged, &dialog, [&] {
        QSignalBlocker block(query);
        query.clear();
        if (pages.currentIndex() == 2) {
            QSignalBlocker pause(lineFilter);
            lineFilter.clear();
            lineFilter.addItem("全部线路", 0);
            for (int id : lines.searchLines())
                lineFilter.addItem(QString::fromStdString(lines.getLine(id)->lineNumber), id);
        }
        reload();
    });

    auto editItem = [&](int id) {
        if (pages.currentIndex() == 0) {
            QString old = id ? QString::fromStdString(stations.getStation(id)->name) : "";
            bool ok;
            auto value = QInputDialog::getText(&dialog, id ? "修改站名" : "新增站点",
                "站点名称", QLineEdit::Normal, old, &ok).trimmed();
            if (!ok || value.isEmpty()) return;
            if (id) stations.renameStation(id, value.toStdString());
            else stations.addStation(value.toStdString());
        } else if (pages.currentIndex() == 1) {
            if (!editLine(&dialog, id)) return;
        } else if (!editRecord(&dialog, id)) return;
        changed();
    };
    connect(&add, &QPushButton::clicked, &dialog, [&] { editItem(0); });
    connect(&edit, &QPushButton::clicked, &dialog, [&] { editItem(selectedId()); });
    connect(&table, &QTableWidget::cellDoubleClicked, &dialog, [&] { editItem(selectedId()); });
    connect(&toggle, &QPushButton::clicked, &dialog, [&] {
        int id = selectedId();
        if (pages.currentIndex() == 0) stations.setStationOpen(id, !stations.getStation(id)->isOpen);
        else lines.setLineOpen(id, !lines.getLine(id)->isOpen);
        changed();
    });
    connect(&remove, &QPushButton::clicked, &dialog, [&] {
        int id = selectedId(), page = pages.currentIndex();
        QString note = QString("确定删除编号为 %1 的%2吗？").arg(id).arg(pages.tabText(page));
        if (page == 0) note += "\n所有相关线路将同步删除该站并合并区间时间。";
        if (QMessageBox::question(&dialog, "确认删除", note, QMessageBox::Yes | QMessageBox::No,
                                  QMessageBox::No) != QMessageBox::Yes) return;
        bool ok;
        if (page == 0) ok = stations.deleteStation(id);
        else if (page == 1) ok = lines.deleteLine(id);
        else ok = records.deleteRecord(id);
        if (ok) changed();
        else QMessageBox::warning(&dialog, "无法删除", page == 0 ?
            "部分线路将不足两个不同的站点，请先修改相关线路。" : "该线路还有运行记录，可以先暂停运营。");
    });

    connect(&backup, &QPushButton::clicked, &dialog, [&] {
        QString file = QFileDialog::getSaveFileName(&dialog, "导出备份", "公交备份.txt", "公交数据 (*.txt)");
        if (!file.isEmpty() && !db.save(file.toLocal8Bit().toStdString()))
            QMessageBox::warning(&dialog, "导出失败", "请检查保存位置。");
    });
    connect(&restore, &QPushButton::clicked, &dialog, [&] {
        QString file = QFileDialog::getOpenFileName(&dialog, "选择备份", "", "公交数据 (*.txt)");
        if (file.isEmpty()) return;
        if (QMessageBox::question(&dialog, "恢复备份", "这将替换所有数据和账号，并退出登录。是否继续？",
                                  QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) return;
        if (!db.load(file.toLocal8Bit().toStdString())) {
            QMessageBox::warning(&dialog, "恢复失败", "文件内容不完整或格式有误，当前数据已保留。");
            return;
        }
        db.autoSave();  // load 只负责读取。确认恢复成功后再写回工作文件。
        changed();
        logout();  // 恢复后账号表可能已变，退出原有身份
        dialog.accept();
    });
    reload();
    dialog.exec();
    refresh();
}

void Window::previewClosure(QWidget* parent, int lineId) {
    const Line& line = *lines.getLine(lineId);
    QDialog dialog(parent);
    dialog.setWindowTitle(QString::fromStdString(line.lineNumber) + " 停运影响预览");
    dialog.resize(1000, 580);
    auto* root = new QHBoxLayout(&dialog);
    auto* left = new QVBoxLayout;
    left->setContentsMargins(12, 12, 12, 12);
    left->setSpacing(12);
    left->addWidget(new QLabel("选择出发站"));
    QComboBox start;
    for (int id : stations.searchStations()) {
        if (stations.getStation(id)->isOpen) start.addItem(stationName(db, id), id);
    }
    const auto& stops = line.stops[line.stops[0].empty() ? 1 : 0];
    int index = start.findData(stops[0].stationId);
    if (index >= 0) start.setCurrentIndex(index);
    left->addWidget(&start);
    QLabel count;
    QListWidget lost;
    lost.setFixedWidth(185);
    left->addWidget(&count);
    left->addWidget(&lost);
    left->addWidget(new QLabel("仅预览，不会改变运营状态。"));
    root->addLayout(left);
    BusMap view;
    root->addWidget(&view, 1);
    auto update = [&] {
        int id = start.currentData().toInt();
        auto ids = lines.affectedStations(id, lineId);
        view.draw(db, {}, 0, id);
        lost.clear();
        count.setText(id ? QString("停运后无法到达 %1 站").arg(ids.size()) : "暂无开放站点");
        for (int station : ids) {
            lost.addItem(stationName(db, station));
            QPointF p = view.stationPoint(station);
            view.scene()->addEllipse(p.x()-16, p.y()-16, 32, 32, QPen(QColor("#de3748"), 4),
                                     QColor(232, 70, 75, 65));
        }
    };
    connect(&start, &QComboBox::currentIndexChanged, &dialog, update);
    update();
    dialog.exec();
}

bool Window::editRecord(QWidget* parent, int id) {
    if (!db.lines.size()) {
        QMessageBox::information(parent, "运行记录", "请先添加公交线路。");
        return false;
    }
    RunRecord r;
    if (id) r = *records.getRecord(id);
    QDialog dialog(parent);
    dialog.setWindowTitle(id ? "修改运行记录" : "新增运行记录");
    dialog.setMinimumWidth(370);
    auto* form = new QFormLayout(&dialog);
    form->setContentsMargins(22, 22, 22, 22);
    form->setSpacing(12);
    QComboBox lineBox, direction;
    for (int lineId : lines.searchLines())
        lineBox.addItem(QString::fromStdString(lines.getLine(lineId)->lineNumber), lineId);
    if (id) lineBox.setCurrentIndex(lineBox.findData(r.lineId));
    auto fillDirections = [&] {
        direction.clear();
        const Line& line = *lines.getLine(lineBox.currentData().toInt());
        for (int d = 0; d < 2; ++d) {
            const auto& stops = line.stops[d];
            if (stops.empty()) continue;
            QString end = stationName(db, stops[stops.size()-1].stationId);
            direction.addItem((d == 0 ? "正向 · 往 " : "反向 · 往 ") + end, d);
        }
    };
    fillDirections();
    if (id) direction.setCurrentIndex(direction.findData(r.direction));
    connect(&lineBox, &QComboBox::currentIndexChanged, &dialog, fillDirections);
    QDateEdit date(id ? QDate::fromString(QString::number(r.date), "yyyyMMdd") : QDate::currentDate());
    date.setCalendarPopup(true);
    date.setDisplayFormat("yyyy-MM-dd");
    QTimeEdit planned(id ? QTime(0, 0).addSecs(r.scheduledTime * 60) : QTime(8, 0));
    QTimeEdit actual(id ? QTime(0, 0).addSecs(r.actualTime * 60) : planned.time());
    QSpinBox passengers;
    passengers.setRange(0, 99999);
    passengers.setValue(r.passengerCount);
    form->addRow("线路", &lineBox);
    form->addRow("方向", &direction);
    form->addRow("运营日期", &date);
    QCheckBox plannedNext("次日"), actualNext("次日");
    for (auto* field : {&planned, &actual}) {
        field->setDisplayFormat("HH:mm");
        auto* row = new QHBoxLayout;
        row->addWidget(field, 1);
        auto* tomorrow = field == &planned ? &plannedNext : &actualNext;
        tomorrow->setChecked((field == &planned ? r.scheduledTime : r.actualTime) >= 1440);
        row->addWidget(tomorrow);
        form->addRow(field == &planned ? "计划发车" : "实际发车", row);
    }
    form->addRow("客流量", &passengers);
    auto* save = new QPushButton("保存记录");
    save->setObjectName("primary");
    form->addRow(save);
    connect(save, &QPushButton::clicked, &dialog, [&] {
        r.lineId = lineBox.currentData().toInt();
        r.direction = direction.currentData().toInt();
        r.date = date.date().toString("yyyyMMdd").toInt();
        r.scheduledTime = planned.time().msecsSinceStartOfDay() / 60000 + (plannedNext.isChecked() ? 1440 : 0);
        r.actualTime = actual.time().msecsSinceStartOfDay() / 60000 + (actualNext.isChecked() ? 1440 : 0);
        r.passengerCount = passengers.value();
        if (id ? records.updateRecord(r) : records.addRecord(r) > 0) dialog.accept();
        else QMessageBox::warning(&dialog, "无法保存", "请检查线路、方向和日期。");
    });
    return dialog.exec() == QDialog::Accepted;
}
