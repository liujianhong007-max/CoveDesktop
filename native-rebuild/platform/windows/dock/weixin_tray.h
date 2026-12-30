#pragma once
#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <objbase.h>
#include <uiautomation.h>
#include <wrl/client.h>
#include <atomic>
#include <new>
#include <filesystem>
#include <string_view>

namespace lume::platform::windows::dock_sources::weixin {
inline bool QtClass(HWND h, std::wstring_view tail) {
    wchar_t cls[96]{};
    if (!GetClassNameW(h, cls, ARRAYSIZE(cls))) return false;
    const std::wstring_view name(cls);
    return name.substr(0, 2) == L"Qt" && name.size() > 2 + tail.size() &&
        name.substr(name.size() - tail.size()) == tail &&
        name.substr(2, name.size() - 2 - tail.size()).find_first_not_of(L"0123456789") == std::wstring_view::npos;
}

// Weixin 4.x keeps the real top-level window when Esc hides it. Only this
// specific main window may stand in for an app. Do not expose background
// services, the Qt tray message window, chat popups or other desktops.
inline bool MainCaption(HWND h) {
    if (!QtClass(h, L"QWindowIcon")) return false;
    wchar_t title[16]{};
    return GetWindowTextW(h, title, ARRAYSIZE(title)) &&
        (!wcscmp(title, L"微信") || !wcscmp(title, L"Weixin") || !wcscmp(title, L"WeChat"));
}
inline bool SmallPanel(HWND h) {
    // The current client also keeps a small hidden top-level panel with
    // exactly the same caption and Qt class. It is not the chat window.
    WINDOWPLACEMENT placement{};
    placement.length = sizeof(placement);
    if (!GetWindowPlacement(h, &placement)) return false;
    const auto& bounds = placement.rcNormalPosition;
    const auto dpi = GetDpiForWindow(h);
    return dpi && (bounds.right - bounds.left < MulDiv(400, dpi, 96) ||
        bounds.bottom - bounds.top < MulDiv(300, dpi, 96));
}
inline bool MainFrame(HWND h) {
    const auto style = GetWindowLongPtrW(h, GWL_STYLE);
    if ((style & WS_CHILD) || !(style & WS_MINIMIZEBOX) ||
        !(style & WS_MAXIMIZEBOX) || GetWindow(h, GW_OWNER) || !IsWindowEnabled(h)) return false;
    if (GetWindowLongPtrW(h, GWL_EXSTYLE) & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false;
    if (!MainCaption(h) || SmallPanel(h)) return false;
    DWORD cloaked = 0;
    return SUCCEEDED(DwmGetWindowAttribute(h, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && !cloaked;
}

inline bool TrayMainFrame(HWND h) {
    return !IsWindowVisible(h) && MainFrame(h);
}

inline bool IsWeixinImage(const std::wstring& path) {
    return _wcsicmp(std::filesystem::path(path).filename().c_str(), L"Weixin.exe") == 0;
}

inline HWND TrayEndpoint(HWND frame) {
    DWORD pid = 0;
    const DWORD thread = GetWindowThreadProcessId(frame, &pid);
    if (!thread || !pid) return nullptr;
    HWND endpoint = nullptr;
    EnumThreadWindows(thread, [](HWND candidate, LPARAM arg) -> BOOL {
        if (IsWindowVisible(candidate) || !QtClass(candidate, L"WxTrayIconMessageWindowClass")) return TRUE;
        *reinterpret_cast<HWND*>(arg) = candidate;
        return FALSE;
    }, reinterpret_cast<LPARAM>(&endpoint));
    DWORD owner = 0;
    return endpoint && GetWindowThreadProcessId(endpoint, &owner) == thread && owner == pid ? endpoint : nullptr;
}

inline bool RegisteredTrayIcon(HWND endpoint, RECT& rect) {
    NOTIFYICONIDENTIFIER icon{};
    icon.cbSize = sizeof(icon);
    icon.hWnd = endpoint;
    icon.uID = 0;
    return endpoint && SUCCEEDED(Shell_NotifyIconGetRect(&icon, &rect));
}

// Let Weixin restore its own Qt widget state. Forcing a hidden HWND visible
// leaves its Qt object hidden, so title dragging and Esc can stop responding.
inline bool RequestTrayActivation(HWND h, HWND tray, DWORD pid, bool inspectOnly = false) {
    using Microsoft::WRL::ComPtr;
    RECT icon{};
    if (!tray || !RegisteredTrayIcon(tray, icon) || IsRectEmpty(&icon)) return false;
    ComPtr<IUIAutomation> api;
    if (FAILED(CoCreateInstance(__uuidof(CUIAutomation8), nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&api)))) return false;
    if (ComPtr<IUIAutomation2> limits; SUCCEEDED(api.As(&limits))) {
        limits->put_ConnectionTimeout(400);
        limits->put_TransactionTimeout(600);
    }
    const HWND shell=FindWindowW(L"Shell_TrayWnd",nullptr);
    DWORD shellPid=0;
    if(!shell||!GetWindowThreadProcessId(shell,&shellPid))return false;
    const auto matches=[&](IUIAutomationElement* button){
        int provider=0;RECT r{};
        if(!button||FAILED(button->get_CurrentProcessId(&provider))||static_cast<DWORD>(provider)!=shellPid||
           FAILED(button->get_CurrentBoundingRectangle(&r))||!EqualRect(&r,&icon))return false;
        BSTR cls=nullptr,label=nullptr;
        button->get_CurrentClassName(&cls);button->get_CurrentName(&label);
        const bool ok=cls&&!wcscmp(cls,L"SystemTray.NormalButton")&&label&&
            (wcsstr(label,L"微信")||wcsstr(label,L"Weixin")||wcsstr(label,L"WeChat"));
        SysFreeString(cls);SysFreeString(label);return ok;
    };
    ComPtr<IUIAutomationElement> element;
    if(GetPropW(shell,L"Lume.Taskbar.FullyHidden.v1")||!IsWindowVisible(shell)) {
        // Hidden or click-through Explorer is not a hit-test target. Search
        // only its notification buttons, requiring the same registered rect.
        ComPtr<IUIAutomationElement> root;
        ComPtr<IUIAutomationCondition> buttons;
        ComPtr<IUIAutomationElementArray> candidates;
        VARIANT cls{};cls.vt=VT_BSTR;cls.bstrVal=SysAllocString(L"SystemTray.NormalButton");
        if(!cls.bstrVal)return false;
        const auto created=api->CreatePropertyCondition(UIA_ClassNamePropertyId,cls,&buttons);
        VariantClear(&cls);
        // Hidden Windows 11 Shell_TrayWnd exposes an empty accessibility tree.
        // Its XAML bridge still exposes the notifications and registered bounds.
        HWND host=FindWindowExW(shell,nullptr,L"Windows.UI.Composition.DesktopWindowContentBridge",nullptr);
        if(!host)host=shell;
        DWORD hostPid=0;
        if(!GetWindowThreadProcessId(host,&hostPid)||hostPid!=shellPid||GetAncestor(host,GA_ROOT)!=shell)return false;
        if(FAILED(created)||!buttons||FAILED(api->ElementFromHandle(host,&root))||!root||
           FAILED(root->FindAll(TreeScope_Descendants,buttons.Get(),&candidates))||!candidates)return false;
        int count=0;
        if(FAILED(candidates->get_Length(&count))||count>256)return false;
        for(int i=0;i<count;++i){
            ComPtr<IUIAutomationElement> candidate;
            if(SUCCEEDED(candidates->GetElement(i,&candidate))&&matches(candidate.Get())){
                if(element)return false;
                element=candidate;
            }
        }
    }else{
        const POINT center{(icon.left+icon.right)/2,(icon.top+icon.bottom)/2};
        if(FAILED(api->ElementFromPoint(center,&element))||!element)return false;
        ComPtr<IUIAutomationTreeWalker> walker;
        if(FAILED(api->get_ControlViewWalker(&walker))||!walker)return false;
        for(int depth=0;depth<3&&!matches(element.Get());++depth){
            ComPtr<IUIAutomationElement> parent;
            if(FAILED(walker->GetParentElement(element.Get(),&parent))||!parent)return false;
            element=parent;
        }
    }
    if(!matches(element.Get()))return false;
    ComPtr<IUIAutomationInvokePattern> invoke;
    if (FAILED(element->GetCurrentPatternAs(UIA_InvokePatternId, IID_PPV_ARGS(&invoke))) || !invoke) return false;
    RECT current{};
    DWORD owner = 0;
    if (!GetWindowThreadProcessId(h, &owner) || owner != pid || !TrayMainFrame(h) ||
        TrayEndpoint(h) != tray || !RegisteredTrayIcon(tray, current) || !EqualRect(&icon, &current)) return false;
    return inspectOnly || SUCCEEDED(invoke->Invoke());
}

struct Activation {
    HWND frame;
    HWND tray;
    DWORD pid;
};
inline std::atomic_bool activating = false;

// Keep Explorer and UI Automation work off the desktop message thread.
inline void CALLBACK ActivateOnWorker(PTP_CALLBACK_INSTANCE, void* data) {
    const Activation request = *static_cast<Activation*>(data);
    delete static_cast<Activation*>(data);
    if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) {
        RequestTrayActivation(request.frame, request.tray, request.pid);
        CoUninitialize();
    }
    activating = false;
}

inline bool ShowMainFrame(HWND h) {
    DWORD pid = 0;
    if (!GetWindowThreadProcessId(h, &pid) || !TrayMainFrame(h)) return false;
    const auto tray = TrayEndpoint(h);
    if (!tray || activating.exchange(true)) return false;
    auto* work = new(std::nothrow) Activation{h, tray, pid};
    if (!work || !TrySubmitThreadpoolCallback(ActivateOnWorker, work, nullptr)) {
        delete work;
        activating = false;
        return false;
    }
    return true;
}
}  // namespace lume::platform::windows::dock_sources::weixin
