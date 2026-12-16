#include "Client.h"

namespace smarttransit::ui {
namespace {

void exportData(Session& s)
{
    auto path = s.ask("导出路径", "请使用 .stbus 扩展名，包含完整 13 张业务表。", "export.stbus");
    s.confirm("将写入 " + path + "。已有同名文件会被替换。");
    take(s.app.exportData(path));
    s.report("已导出至 " + path);
}

void replace(Session& s, const std::string& file)
{
    const auto version = s.app.networkStats().version;
    s.confirm("将从 " + file + " 恢复并替换当前全部业务数据。请先保留需要的备份。");
    take(s.app.importData(file, *version));
    s.report("已完成恢复，图与班次索引已重建。");
}

void importData(Session& s)
{
    replace(s, s.ask("导入路径", "选择之前导出的 .stbus 存档", "export.stbus"));
}

void backup(Session& s)
{
    const auto file = defaultBackup();
    s.confirm("备份当前数据到 " + file + "。已有快捷备份会被替换。");
    take(s.app.exportData(file));
    s.report("已备份至 " + file);
}

void restore(Session& s) { replace(s, defaultBackup()); }

void reset(Session& s)
{
    const auto version = s.app.networkStats().version;
    s.confirm("恢复内置示例会替换所有当前业务数据。请先保留需要的备份。");
    take(s.app.resetDemo(*version));
    s.report("演示线网已恢复");
}

} // namespace

Menu archiveMenu()
{
    return {"存档管理", true, {
        {"导出存档", exportData}, {"导入存档", importData}, {"快捷备份", backup},
        {"从快捷备份恢复", restore}, {"恢复内置示例", reset}
    }};
}

} // namespace smarttransit::ui
