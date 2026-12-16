#include "Snapshot.h"
#include "Ports/TransitStore.h"

#include <filesystem>
#include <fstream>

namespace smarttransit {
namespace fs = std::filesystem;

std::string readFile(const std::string& name, std::string& text, bool& found)
{
    found = false;
    text.clear();
    if (name.empty()) return "请选择存档文件";
    const auto path = fs::u8path(name);
    std::error_code ec;
    if (!fs::exists(path, ec)) return ec ? "无法访问存档路径" : "";
    const auto length = fs::file_size(path, ec);
    if (ec || length == 0 || length > maxSnapshotBytes) return "存档为空、过大或无法读取";
    std::ifstream input(path, std::ios::binary);
    text.resize(static_cast<std::size_t>(length));
    if (!input.read(text.data(), static_cast<std::streamsize>(length))) return "读取存档失败";
    found = true;
    return {};
}

namespace {

// 同目录先写副本，回读一致后再替换。写入期间另一个实例不能取得同一目录。
std::string replaceFile(const std::string& name, const std::string& text, const std::string* expected)
{
    if (name.empty()) return "请选择存档文件";
    if (text.size() > maxSnapshotBytes || text.find('\0') != std::string::npos) return "存档大小或内容无效";
    const auto target = fs::u8path(name);
    auto folder = target;
    folder += ".writing";
    const auto part = folder / "next";
    std::error_code ec;
    if (!target.parent_path().empty()) fs::create_directories(target.parent_path(), ec);
    if (ec || !fs::create_directory(folder, ec)) return "存档正在写入或目录不可写";

    std::string error, copy;
    bool found = false;
    if (expected) {
        error = readFile(name, copy, found);
        if (error.empty() && copy != *expected) error = "存档已被其他实例修改，请重新打开";
    }
    if (error.empty()) {
        std::ofstream out(part, std::ios::binary);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        out.close();
        if (!out) error = "写入存档副本失败";
    }
    if (error.empty()) {
        error = readFile(part.u8string(), copy, found);
        if (error.empty() && copy != text) error = "写入后核对失败";
    }
    if (error.empty()) {
        fs::rename(part, target, ec);
        if (ec) error = "无法替换目标文件，原存档保留";
    }
    if (!error.empty()) fs::remove(part, ec);
    fs::remove(folder, ec);
    return error;
}

class FileStore final : public TransitStore {
public:
    explicit FileStore(const std::string& path) : path_(path) {}

    std::string load(TransitTables& draft, bool& found) override
    {
        auto error = readFile(path_, previous_, found);
        if (!error.empty() || !found) return error;
        return readSnapshot(previous_, draft);
    }

    std::string save(const TransitTables& draft) override
    {
        auto text = writeSnapshot(draft);
        auto error = replaceFile(path_, text, &previous_);
        if (error.empty()) previous_.swap(text);
        return error;
    }

    bool owns(const std::string& name) const override
    {
        std::error_code ec;
        return fs::equivalent(fs::u8path(path_), fs::u8path(name), ec) && !ec;
    }

private:
    std::string path_;
    std::string previous_;
};

} // namespace

std::string writeFile(const std::string& name, const std::string& text)
{
    return replaceFile(name, text, nullptr);
}

std::unique_ptr<TransitStore> fileStore(const std::string& path)
{
    return std::make_unique<FileStore>(path);
}

} // namespace smarttransit
