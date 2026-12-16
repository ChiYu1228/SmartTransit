#include "Canvas.h"
#include "Resources.h"
#include <atlconv.h>

// 使用 Windows 自带的主题控件，支持编辑框的输入提示。
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace smarttransit::desktop {

CString wide(const std::string& text)
{
    return CString(CA2W(text.c_str(), CP_UTF8));
}

std::string utf8(const CString& text)
{
    return std::string(CW2A(text.GetString(), CP_UTF8));
}

namespace {

class LoginDialog final : public CDialog {
public:
    LoginDialog(ISmartTransit& core, bool admin)
        : CDialog(IDD_SIGNIN), app(core), administrator(admin) {}

protected:
    BOOL OnInitDialog() override
    {
        CDialog::OnInitDialog();
        SetDlgItemText(IDC_ACCOUNT,administrator?L"admin":L"passenger");
        GetDlgItem(IDC_PASSWORD)->SetFocus();
        return FALSE;
    }

    void OnOK() override
    {
        CString name, password;
        GetDlgItemText(IDC_ACCOUNT,name);
        GetDlgItemText(IDC_PASSWORD,password);
        auto result=app.login(utf8(name),utf8(password));
        if (result.ok()) { CDialog::OnOK(); return; }
        SetDlgItemText(IDC_LOGIN_ERROR,wide(result.message));
        SetDlgItemText(IDC_PASSWORD,L"");
        GetDlgItem(IDC_PASSWORD)->SetFocus();
    }

private:
    ISmartTransit& app;
    bool administrator;
};

} // namespace

void DialogScreen::login(ISmartTransit& core,bool admin)
{
    LoginDialog dialog(core,admin);
    dialog.DoModal();
}

void DialogScreen::run(ui::Session& session,const ui::Command& command)
{
    if (!value_.GetSafeHwnd()) {
        CRect empty(0,0,0,0);
        notes_.Create(WS_CHILD|WS_VSCROLL|ES_MULTILINE|ES_AUTOVSCROLL|ES_READONLY,empty,&host_,IDC_DESCRIPTION);
        value_.Create(WS_CHILD|ES_AUTOHSCROLL,empty,&host_,IDC_VALUE);
    }
    command_=wide(command.title);
    step_=0;
    session.run(command);
    command_.Empty();
    value_.ShowWindow(SW_HIDE);
    notes_.ShowWindow(SW_HIDE);
    host_.SetFocus();
    host_.Invalidate(FALSE);
    if (closing_) host_.PostMessage(WM_CLOSE);
}

void DialogScreen::finish(bool accept,bool closeWindow)
{
    if (accept && choosing() && selected_<0) return;
    closing_=closeWindow;
    host_.EndModalLoop(accept?IDOK:IDCANCEL);
}

bool DialogScreen::prompt(const std::string& title,const std::string& text)
{
    if (closing_) return false;
    heading_=wide(title);
    context_=wide(text);
    context_.Replace(L"\r\n",L"\n");
    context_.Replace(L"\n",L"\r\n");
    notes_.SetWindowText(context_);
    notes_.SetSel(0,0);
    bool typing=!result_ && !compact_;
    if (!typing) value_.ShowWindow(SW_HIDE);
    if (choosing()) notes_.ShowWindow(SW_HIDE);
    host_.Invalidate(FALSE);
    host_.UpdateWindow();
    if (typing) {
        value_.SetFocus();
        value_.SetSel(0,-1);
    } else host_.SetFocus();
    // 此处等待本次输入。MFC 继续处理绘制、移动和缩放消息。
    return host_.RunModalLoop(MLF_NOIDLEMSG|MLF_NOKICKIDLE)==IDOK;
}

std::optional<std::string> DialogScreen::read(const std::string& title,const std::string& context,
                                              const std::string& initial,bool secret)
{
    result_=false;
    ++step_;
    value_.SetCueBanner(L"");
    value_.SetPasswordChar(secret?L'●':0);
    value_.SetWindowText(wide(initial));
    if (!prompt(title,context)) return std::nullopt;
    CString value;
    value_.GetWindowText(value);
    return utf8(value);
}

std::optional<std::string> DialogScreen::select(const std::string& title,
                                                const std::vector<ui::Option>& options,int initial)
{
    ++step_;
    result_=false;
    options_=options;
    compact_=initial>=0 && options.size()<=7;
    for (const auto& item:options) if (wide(item.label).GetLength()>8) compact_=false;
    value_.SetPasswordChar(0);
    value_.SetCueBanner(L"输入名称或编号",TRUE);
    value_.SetWindowText(L"");
    filter();
    for (int i=0;i<int(options.size());++i) {
        if (int(options[i].id)==initial) chooseRow(i);
    }
    std::optional<std::string> answer;
    if (prompt(title,"") && selected_>=0)
        answer=std::to_string(options_[matches_[selected_]].id);
    options_.clear();
    compact_=false;
    return answer;
}

void DialogScreen::filter()
{
    if (!choosing()) return;
    CString key;
    if (!compact_) value_.GetWindowText(key);
    key.Trim();
    key.MakeLower();
    matches_.clear();
    selected_=-1;
    first_=0;
    for (int i=0;i<int(options_.size());++i) {
        auto name=wide(options_[i].label);
        auto id=wide(std::to_string(options_[i].id));
        name.MakeLower();
        if (!key.IsEmpty() && name.Find(key)<0 && id.Find(key)<0) continue;
        matches_.push_back(i);
    }
    // 只有一个匹配项时才自动选中，多个站台由管理员明确选择。
    if (!key.IsEmpty() && matches_.size()==1) selected_=0;
    host_.Invalidate(FALSE);
}

void DialogScreen::chooseRow(int row)
{
    if (first_+row<0 || first_+row>=int(matches_.size())) return;
    selected_=first_+row;
    if (!compact_) first_=std::clamp(first_,std::max(0,selected_-4),selected_);
    host_.Invalidate(FALSE);
}

void DialogScreen::moveChoice(int offset)
{
    if (matches_.empty()) return;
    int row=selected_<0?first_:std::clamp(selected_+offset,0,int(matches_.size())-1);
    chooseRow(row-first_);
}

void DialogScreen::scrollChoices(int rows)
{
    if (compact_ || matches_.size()<=5) return;
    first_=std::clamp(first_+rows,0,int(matches_.size())-5);
    if (selected_<first_ || selected_>=first_+5) selected_=-1;
    host_.Invalidate(FALSE);
}

void DialogScreen::show(const std::string& title,const std::string& text)
{
    if (!active()) {
        host_.MessageBox(wide(text),wide(title),MB_OK|MB_ICONINFORMATION);
        return;
    }
    result_=true;
    prompt(title,text);
}

void DialogScreen::position(CEdit& edit,CRect rect)
{
    CRect old;
    edit.GetWindowRect(&old);
    host_.ScreenToClient(&old);
    if (old!=rect) edit.MoveWindow(rect);
    if (!(edit.GetStyle()&WS_VISIBLE)) edit.ShowWindow(SW_SHOW);
}

int DialogScreen::drawOptions(Canvas& c,int x,int y,int width,int action)
{
    if (compact_) {
        int w=(width-14)/2;
        for (int i=0;i<int(options_.size());++i)
            c.button(x+(i%2)*(w+14),y+(i/2)*58,w,45,wide(options_[i].label),action+i,i==selected_);
        return y+58*((int(options_.size())+1)/2)+18;
    }
    c.box(x,y,width,49,RGB(133,169,235),10);
    c.box(x+1,y+1,width-2,47,white,9);
    position(value_,{c.screenX(x+15),c.px(y+12),c.screenX(x+width-15),c.px(y+39)});
    y+=65;
    if (matches_.empty()) c.text(x,y,width,44,L"没有找到匹配项",16,soft);
    int count=int(matches_.size());
    for (int i=0;i<5 && first_+i<count;++i) {
        const auto& item=options_[matches_[first_+i]];
        bool on=selected_==first_+i;
        int top=y+50*i;
        if (on || c.hover==action+i) c.box(x,top,width,47,on?ice:paper,8);
        c.text(x+15,top,width-139,47,wide(item.label),17,on?blue:ink,on);
        c.text(x+width-122,top,107,47,wide("#"+std::to_string(item.id)),15,soft,false,DT_RIGHT);
        c.hit(x,top,width,47,action+i);
    }
    if (count>5) {
        auto page=std::to_string(first_+1)+" – "+std::to_string(std::min(first_+5,count))+" / "+std::to_string(count);
        c.text(x+width-213,y+265,142,44,wide(page),15,soft,false,DT_CENTER);
        if (first_) c.button(x+width-269,y+268,50,38,L"↑",action+8);
        if (first_+5<count) c.button(x+width-62,y+268,50,38,L"↓",action+9);
    }
    return y+265;
}

void DialogScreen::draw(Canvas& c,int x,int width,int accept,int cancel,int choice)
{
    if (size_!=c.px(17)) {
        size_=c.px(17);
        value_.SetFont(nullptr,FALSE);
        notes_.SetFont(nullptr,FALSE);
        font_.DeleteObject();
        font_.CreateFont(-size_,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
        notes_.SetFont(&font_);
        value_.SetFont(&font_);
    }
    c.text(x,102,width-128,48,command_,24,ink,true);
    if (!result_) c.text(x+width-121,102,121,48,wide("第 "+std::to_string(step_)+" 步"),15,soft,false,DT_RIGHT);
    c.stroke(x,172,x+width,172,line);
    int y=196;
    if (command_!=heading_ || !result_) {
        c.text(x,y,width,45,heading_,19,result_?red:ink,true);
        y+=56;
    }
    if (choosing()) y=drawOptions(c,x,y,width,choice);
    else if (!context_.IsEmpty()) {
        if (context_.Find(L'\n')<0 && context_.GetLength()*18<width-10) {
            notes_.ShowWindow(SW_HIDE);
            c.text(x,y,width,43,context_,17,result_?ink:soft);
            y+=65;
        } else {
            int h=std::min(420,c.h-y-(result_?125:207));
            c.box(x,y,width,h,GetSysColor(COLOR_3DFACE),10);
            position(notes_,{c.screenX(x+15),c.px(y+15),c.screenX(x+width-9),c.px(y+h-15)});
            y+=h+21;
        }
    } else notes_.ShowWindow(SW_HIDE);
    if (!result_ && !choosing()) {
        c.box(x,y,width,52,RGB(133,169,235),10);
        c.box(x+1,y+1,width-2,50,white,9);
        position(value_,{c.screenX(x+15),c.px(y+14),c.screenX(x+width-15),c.px(y+40)});
        y+=78;
    }
    if (!choosing() || selected_>=0) c.button(x,y,118,44,result_?L"返回":L"确定",accept,true);
    else {
        c.box(x,y,118,44,paper,9);
        c.text(x,y,118,44,L"确定",15,soft,false,DT_CENTER);
    }
    if (!result_) c.button(x+132,y,105,44,L"取消",cancel);
}

} // namespace smarttransit::desktop
