#include "MainFrame.h"

#include <SmartTransit/SmartTransit.h>
#include <shellapi.h>

using namespace smarttransit;

namespace {

class TransitApp final : public CWinApp {
public:
    BOOL InitInstance() override
    {
        SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        if (!CWinApp::InitInstance()) return FALSE;
        Gdiplus::GdiplusStartupInput graphics;
        if (Gdiplus::GdiplusStartup(&token_, &graphics, nullptr) != Gdiplus::Ok) return FALSE;

        try {
            int count = 0;
            auto params = CommandLineToArgvW(GetCommandLineW(), &count);
            std::vector<std::string> args;
            if (params) {
                for (int i = 1; i < count; ++i) args.push_back(desktop::utf8(params[i]));
                LocalFree(params);
            }
            auto options = ui::startOptions(args);
            core_ = ui::take(openSmartTransit(options));
            auto* frame = new desktop::MainFrame(*core_, options.file);
            CRect work;
            SystemParametersInfo(SPI_GETWORKAREA, 0, &work, 0);
            int w = std::min({1536, work.Width()-24, (work.Height()-64)*8/5});
            if (!frame->Create(nullptr, L"SmartTransit  ·  智能公交管理系统",
                               WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CRect(0, 0, w, w*5/8+36))) return FALSE;
            m_pMainWnd = frame;
            frame->CenterWindow();
            frame->begin();
            frame->ShowWindow(m_nCmdShow);
            frame->UpdateWindow();
            return TRUE;
        } catch (const std::exception& e) {
            AfxMessageBox(desktop::wide(e.what()), MB_ICONERROR);
            return FALSE;
        }
    }

    int ExitInstance() override
    {
        if (token_) Gdiplus::GdiplusShutdown(token_);
        return CWinApp::ExitInstance();
    }

private:
    ULONG_PTR token_ = 0;
    std::unique_ptr<ISmartTransit> core_;
};

TransitApp app;

} // namespace
