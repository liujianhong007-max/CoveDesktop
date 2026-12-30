#pragma once
#include <windows.h>
#include <cwchar>
#include <initializer_list>

namespace lume::platform::windows::shell_surface {
// Shell overlays may cover a monitor without obscuring the desktop behind
// them. Share their identity between widget protection and wallpaper pausing.
inline const wchar_t* FileName(const wchar_t* path) {
    if (!path) return L"";
    const wchar_t* name = path;
    for (const wchar_t* at = path; *at; ++at) if (*at == L'\\' || *at == L'/') name = at + 1;
    return name;
}
// Only transient system UI can continue an existing desktop interaction.
// Capture tools and input panels have separate, longer-lived windows.
inline bool FlyoutImage(const wchar_t* path) {
    const auto name = FileName(path);
    for (const wchar_t* shell : {L"ShellExperienceHost.exe", L"StartMenuExperienceHost.exe", L"SearchHost.exe",
                                 L"SearchApp.exe", L"SearchUI.exe", L"ShellHost.exe"})
        if (_wcsicmp(name, shell) == 0) return true;
    return false;
}
inline bool ShellSurfaceImage(const wchar_t* path) {
    const auto name = FileName(path);
    return FlyoutImage(name) || !_wcsicmp(name, L"TextInputHost.exe") ||
        !_wcsicmp(name, L"SnippingTool.exe") || !_wcsicmp(name, L"ScreenClippingHost.exe");
}
inline bool ExplorerFlyoutClass(const wchar_t* name) {
    if (!name) return false;
    for (const wchar_t* popup : {L"#32768", L"XamlExplorerHostIslandWindow", L"Windows.UI.Core.CoreWindow",
                                 L"Microsoft.UI.Content.PopupWindowSiteBridge", L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd"})
        if (!wcscmp(name, popup)) return true;
    return false;
}
inline bool ExplorerSurfaceClass(const wchar_t* name) {
    return name && *name && wcscmp(name, L"CabinetWClass") != 0 && wcscmp(name, L"ExploreWClass") != 0;
}
inline bool MatchesSurface(HWND window, bool flyoutsOnly) {
    const HWND owner = GetAncestor(window, GA_ROOTOWNER);
    const HWND root = owner ? owner : window;
    DWORD pid = 0, shell = 0;
    GetWindowThreadProcessId(root, &pid); GetWindowThreadProcessId(GetShellWindow(), &shell);
    if (!pid) return false;
    // File Explorer remains an ordinary application, including fullscreen.
    if (shell && pid == shell) {
        wchar_t name[64]{}; GetClassNameW(root, name, 64);
        if (!ExplorerSurfaceClass(name)) return false;
        if (!flyoutsOnly || ExplorerFlyoutClass(name)) return true;
        // A desktop-owned menu may use a separate popup HWND. Never
        // mistake a file browser's menu for an interaction with the desktop.
        return window != root && GetClassNameW(window, name, 64) && ExplorerFlyoutClass(name);
    }
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    wchar_t path[MAX_PATH]{}; DWORD size = MAX_PATH;
    const bool known = QueryFullProcessImageNameW(process, 0, path, &size) &&
        (flyoutsOnly ? FlyoutImage(path) : ShellSurfaceImage(path));
    CloseHandle(process);
    return known;
}
inline bool ShellSurface(HWND window) { return MatchesSurface(window, false); }
inline bool ForegroundFlyout(HWND window) {
    // Refresh and direct restacking may ask once per widget. Cache only
    // the last foreground identity, never a process handle or window list.
    DWORD pid = 0;
    if (!window || !GetWindowThreadProcessId(window, &pid) || pid == GetCurrentProcessId()) return false;
    const HWND root = GetAncestor(window, GA_ROOTOWNER);
    struct Entry { HWND window, root; DWORD pid; ULONGLONG at; bool flyout; };
    static thread_local Entry last{};
    const auto now = GetTickCount64();
    if (last.window != window || last.root != root || last.pid != pid || now - last.at >= 2000)
        last = {window, root, pid, now, MatchesSurface(window, true)};
    return last.flyout;
}
}  // namespace lume::platform::windows::shell_surface
