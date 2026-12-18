#pragma once

#include "API.h"
#include <QtWidgets>
#include <functional>

// 前端共用的显示格式。数据库中仍用分钟、分和整数编号。
QString timeText(int minutes);
QString fareText(int cents);
QString stationName(const Database& db, int id);
QColor lineColor(int id);

class BusMap : public QGraphicsView {
public:
    explicit BusMap(QWidget* parent = nullptr);
    void draw(const Database& db, const Route& route = {}, int lineId = 0, int stationId = 0);
    void fitMap();
    void zoom(double factor);
    QPointF stationPoint(int id) const { return pos.value(id); }

    std::function<void(int)> stationClicked;

protected:
    void wheelEvent(QWheelEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    QMap<int, QPointF> pos;
    QPoint pressed;
    QVariantAnimation animation;
    double fitScale = 1;
};

class Window : public QWidget {
public:
    explicit Window(Database& database);

private:
    Database& db;
    StationAPI stations;
    LineAPI lines;
    RecordAPI records;
    UserAPI users;
    int role = -1;  // 未登录时开放乘客查询

    BusMap* map;
    QTabBar* tabs;
    QLabel* totals;
    QPushButton *account, *admin;
    QWidget* planner;
    QComboBox *from, *to, *search;
    QButtonGroup* strategies;
    QScrollArea* details;

    void refresh();
    void changePage(int page);
    void plan();
    void showLine(int id, int direction);
    void showStation(int id);
    void selectItem(int page, int id);
    QVBoxLayout* clearDetails();
    void lineRow(QVBoxLayout* layout, int id);

    void login();
    void logout();
    void manage();
    void previewClosure(QWidget* parent, int lineId);
    void simulate(int lineId, int direction);
    QPointer<QDialog> simulation;
    bool editLine(QWidget* parent, int id);
    bool editRecord(QWidget* parent, int id);
};
