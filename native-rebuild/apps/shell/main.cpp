#include <windows.h>
#include <tlhelp32.h>
#include "apps/shell/desktop_application.h"
int RunShell(int argc, wchar_t** argv) {
    (void)argc; (void)argv;
#ifdef LUME_NATIVE_TESTING
    return 0;
#else
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    // Do not race another shell over the same taskbar and desktop. Leave it intact.
    DWORD session = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &session)) {
        HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (snapshot != INVALID_HANDLE_VALUE) {
            PROCESSENTRY32W entry{};
            entry.dwSize = sizeof(entry);
            bool active = false;
            for (BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry)) {
                DWORD other = 0;
                if (_wcsicmp(entry.szExeFile, L"LumeShell.exe") == 0 &&
                    ProcessIdToSessionId(entry.th32ProcessID, &other) && session == other) {
                    active = true;
                    break;
                }
            }
            CloseHandle(snapshot);
            if (active) {
                if (!wcsstr(GetCommandLineW(), L"--tray-only"))
                    MessageBoxW(nullptr, L"Lume 正在运行。请先从托盘或顶部菜单退出 Lume，再打开泊岸桌面。",
                                L"泊岸桌面", MB_OK | MB_ICONINFORMATION);
                return 0;
            }
        }
    }
    return RunDesktopApplication(GetModuleHandleW(nullptr));
#endif
}
#ifndef LUME_NATIVE_TESTING
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) { return RunShell(0,nullptr); }
#endif
