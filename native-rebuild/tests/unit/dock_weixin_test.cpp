#include "platform/windows/dock/dock_sources.h"
#include "platform/windows/dock/weixin_tray.h"
#include "platform/windows/organizer/organizer_text.h"
#include <algorithm>
#include <objbase.h>
#include <cstdio>
#include <cstdlib>

namespace src = lume::platform::windows::dock_sources;
namespace wx = src::weixin;
static void Check(bool ok, const char* reason) {
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", reason); std::exit(1); }
}

// --check-local is read-only. --check-local-click explicitly exercises one
// real Dock activation, and only when a hidden session is the sole target.
static int Probe(bool click) {
    const auto ordinary = src::RunningApps(false);
    const auto optedIn = src::RunningApps(true);
    const auto personal = [](const lume::dock::RunningApp& app) {
        return wx::IsWeixinImage(lume::platform::windows::OrganizerWide(app.executable));
    };
    const auto before = std::count_if(ordinary.begin(), ordinary.end(), personal);
    const auto after = std::count_if(optedIn.begin(), optedIn.end(), personal);
    std::printf("Personal Weixin icons: normal=%d, enabled=%d\n", static_cast<int>(before), static_cast<int>(after));
    if (!after) return 2;
    auto app = std::find_if(optedIn.begin(), optedIn.end(), personal);
    if (app->frontWindow != 0) return !click && after == before ? 0 : 1;
    Check(app->frontWindow == 0 && app->windows.empty(), "tray state exposes no window preview");
    lume::dock::Preferences prefs;
    prefs.runningPreview = true;
    prefs.animation = true;
    auto items = lume::dock::DockItemsFor(prefs, {}, optedIn, src::PathKey);
    unsigned running = 0;
    for (const auto& item : items) {
        if (item.path != app->executable) continue;
        Check(item.kind == lume::dock::Kind::Running && item.running && item.window == 0 &&
              item.animationWindows.empty(), "tray entry is a non-pinned running icon without a thumbnail");
        ++running;
    }
    Check(running == 1, "Weixin main window has exactly one running entry");
    std::puts("PASS real hidden main frame -> running section only; no pin or captured preview");
    if (click) {
        Check(after == 1 && src::ActivateProgram(app->executable, false, {}, app->appId, src::MatchScope::Running, true), "click hidden running icon");
        for (int i = 0; i < 60; ++i) {
            Sleep(50);
            const auto current = src::RunningApps(true);
            const auto found = std::find_if(current.begin(), current.end(), personal);
            if (found == current.end()) continue;
            for (const auto hwnd : found->windows) {
                const auto window = reinterpret_cast<HWND>(hwnd);
                if (IsWindowVisible(window) && wx::MainFrame(window) && wx::TrayEndpoint(window)) {
                    std::puts("PASS native tray activation of existing main window");
                    return 0;
                }
            }
        }
        Check(false, "no visible Weixin main window after activation");
    }
    return 0;
}

static LRESULT CALLBACK TestProc(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
    if (message == WM_KEYDOWN && w == VK_ESCAPE) { ShowWindow(hwnd, SW_HIDE); return 0; }
    return DefWindowProcW(hwnd, message, w, l);
}
static void Pump() {
    MSG msg{};
    for (int i = 0; i < 25; ++i) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        Sleep(4);
    }
}
int wmain(int argc, wchar_t** argv) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    if(argc==2&&!wcscmp(argv[1],L"--inspect-tray")){
        CoInitializeEx(nullptr,COINIT_MULTITHREADED);
        int result=2;
        EnumWindows([](HWND h,LPARAM data)->BOOL{
            if(!wx::TrayMainFrame(h))return TRUE;
            const auto tray=wx::TrayEndpoint(h);if(!tray)return TRUE;
            DWORD pid=0;GetWindowThreadProcessId(h,&pid);
            RECT r{};const bool icon=wx::RegisteredTrayIcon(tray,r);
            const bool available=wx::RequestTrayActivation(h,tray,pid,true);
            std::printf("Registered=%d nonempty=%d exact Explorer button available=%d (read-only)\n",
                        icon,!IsRectEmpty(&r),available);
            *reinterpret_cast<int*>(data)=available?0:1;return FALSE;
        },reinterpret_cast<LPARAM>(&result));
        CoUninitialize();return result;
    }
    const bool click = argc == 2 && !wcscmp(argv[1], L"--check-local-click");
    if (argc == 2 && (click || !wcscmp(argv[1], L"--check-local"))) {
        CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        const int rc = Probe(click);
        CoUninitialize();
        return rc;
    }
    Check(wx::IsWeixinImage(L"C:\\Apps\\Weixin.EXE"), "personal client basename");
    for (const auto* other : {L"WXWork.exe",L"WeChatAppEx.exe",L"MyWeixin.exe",L"Weixin.exe.bak",L"foo.exe"})
        Check(!wx::IsWeixinImage(other), "no near matches or helpers");
    // Private, non-interactive desktop: all shown windows are owned by this test.
    const auto original = GetThreadDesktop(GetCurrentThreadId());
    auto name = L"CoveDockTest-" + std::to_wstring(GetCurrentProcessId());
    const auto desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    Check(desktop && SetThreadDesktop(desktop), "create isolated desktop");
    WNDCLASSW wc{}; wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = TestProc;
    const auto frame = [&](const wchar_t* cls, DWORD ex, HWND owner) {
        wc.lpszClassName = cls;
        Check(RegisterClassW(&wc) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS, "register fixture");
        auto h = CreateWindowExW(ex, cls, L"微信", WS_POPUP | WS_CAPTION | WS_MINIMIZEBOX | WS_MAXIMIZEBOX,
                                 50, 40, 1300, 1100, owner, nullptr, wc.hInstance, nullptr);
        Check(h != nullptr, "create fixture");
        return h;
    };
    const auto main = frame(L"Qt51514QWindowIcon", 0, nullptr);
    const auto panel = frame(L"Qt51514QWindowIcon", 0, nullptr);
    SetWindowPos(panel, nullptr, 0, 0, 262, 296, SWP_NOZORDER | SWP_NOACTIVATE);
    Check(!wx::TrayMainFrame(panel), "exclude same-caption hidden secondary frame");
    DestroyWindow(panel);
    for (const auto h : {frame(L"Qt51514WxTrayIconMessageWindowClass", 0, nullptr),
                         frame(L"Qt51514QWindowIcon", WS_EX_TOOLWINDOW, nullptr),
                         frame(L"Qt51514QWindowIcon", 0, main)}) {
        Check(!wx::TrayMainFrame(h), "ignore message, tool and owned windows");
        DestroyWindow(h);
    }
    SetWindowTextW(main, L"Settings");
    Check(!wx::TrayMainFrame(main), "unrelated Qt window");
    SetWindowTextW(main, L"微信");
    ShowWindow(main, SW_SHOW);
    Check(!wx::TrayMainFrame(main), "no duplicate while foreground");
    for (int i = 0; i < 3; ++i) {
        SendMessageW(main, WM_KEYDOWN, VK_ESCAPE, 0);
        Check(!IsWindowVisible(main) && wx::TrayMainFrame(main), "Esc hidden main frame is retained");
        Check(!wx::ShowMainFrame(main), "no registered tray endpoint");
        Pump();
        Check(!IsWindowVisible(main), "never force-show a hidden widget when activation is unavailable");
        const auto endpoint = frame(L"Qt51514WxTrayIconMessageWindowClass", 0, nullptr);
        Check(wx::TrayEndpoint(main) == endpoint, "match dedicated callback window on the same thread");
        RECT missing{};
        Check(!wx::RegisteredTrayIcon(endpoint, missing), "a matching class alone cannot activate a tray icon");
        DestroyWindow(endpoint);
        ShowWindow(main, SW_SHOW);
        Pump();
        Check(IsWindowVisible(main) && !IsIconic(main) && !wx::TrayMainFrame(main), "main frame restored once");
    }
    DestroyWindow(main);
    Check(!wx::TrayMainFrame(main) && !wx::ShowMainFrame(main), "no entry or restart after exit");
    Check(SetThreadDesktop(original) && CloseDesktop(desktop), "release desktop");
    std::puts("PASS 3 Esc cycles, no forced restore, same-caption panel exclusion, tray endpoint and exit");
    return 0;
}
