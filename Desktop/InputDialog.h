#pragma once

#include <afxwin.h>
#include "Client.h"

namespace smarttransit::desktop {

CString wide(const std::string& text);
std::string utf8(const CString& text);

class Canvas;

// 命令仍按 Client 的顺序读取输入，管理页只负责显示当前这一步。
class DialogScreen final : public ui::Screen {
public:
    explicit DialogScreen(CWnd& host) : host_(host) {}
    void login(ISmartTransit& core, bool admin);
    void run(ui::Session& session, const ui::Command& command);
    bool active() const { return !command_.IsEmpty(); }
    void draw(Canvas& c, int x, int width, int accept, int cancel, int choice);
    std::optional<std::string> select(const std::string& title,
                                      const std::vector<ui::Option>& options, int initial) override;
    bool choosing() const { return !options_.empty(); }
    void filter();
    void chooseRow(int row);
    void moveChoice(int offset);
    void scrollChoices(int rows);
    void finish(bool accept, bool closeWindow=false);
    std::optional<std::string> read(const std::string& title, const std::string& context,
                                     const std::string& initial, bool secret) override;
    void show(const std::string& title, const std::string& text) override;

private:
    CWnd& host_;
    CFont font_;
    CEdit notes_, value_;
    CString command_, heading_, context_;
    int size_=0, step_=0;
    bool result_=false, closing_=false, compact_=false;
    std::vector<ui::Option> options_;
    std::vector<int> matches_;
    int selected_=-1, first_=0;
    int drawOptions(Canvas& c,int x,int y,int width,int action);
    bool prompt(const std::string& title, const std::string& text);
    void position(CEdit& edit, CRect rect);
};

} // namespace smarttransit::desktop
