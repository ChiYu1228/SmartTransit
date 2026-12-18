#include "Window.h"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    app.setFont(QFont("Microsoft YaHei UI", 10));
    QFile style(":/style.qss");
    if (style.open(QFile::ReadOnly)) app.setStyleSheet(QString::fromUtf8(style.readAll()));

    // 首次运行可以从空表开始，已有文件损坏时则避免覆盖原数据。
    Database db;
    if (QFile::exists("bus.txt") && !db.load()) {
        QMessageBox::warning(nullptr, "读取失败", "请检查 bus.txt 的内容，原文件已保留。");
        return 1;
    }

    Window window(db);
    window.show();
    return app.exec();
}
