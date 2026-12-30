#pragma once
#include "core/application_settings/application_settings.h"
#include <windows.h>
#include <optional>

namespace lume::platform::windows {
class WallpaperPerformanceDialog {
    using Policy = application_settings::Preferences::PerformanceSettings;
    Policy draft;
    bool english;
    HFONT title{};
    void Populate(HWND dlg) {
        if (english) {
            SetWindowTextW(dlg,L"Cove   ·   Wallpaper performance");
            SetDlgItemTextW(dlg,101,L"Pause animated wallpaper");
            SetDlgItemTextW(dlg,102,L"Full screen");
            SetDlgItemTextW(dlg,103,L"Displays");
            SetDlgItemTextW(dlg,115,L"Restart wallpaper after unlocking");
            SetDlgItemTextW(dlg,IDOK,L"Apply");
            SetDlgItemTextW(dlg,IDCANCEL,L"Cancel");
        }
        LOGFONTW lf{};
        if(GetObjectW(reinterpret_cast<HFONT>(SendMessageW(dlg,WM_GETFONT,0,0)),sizeof(lf),&lf)) {
            lf.lfWeight=FW_BOLD;
            title=CreateFontIndirectW(&lf);
            if(title)SendDlgItemMessageW(dlg,101,WM_SETFONT,reinterpret_cast<WPARAM>(title),TRUE);
        }
        const wchar_t* labels[]={L"Another app is full screen",L"Another app has focus",L"On battery power",
            L"Energy saver is active",L"During remote desktop sessions"};
        const std::string* choices[]={&draft.fullscreenBehavior,&draft.focusBehavior,&draft.batteryBehavior,
            &draft.powerSaverBehavior,&draft.remoteDesktopBehavior};
        for(int k=0;k<5;k++) {
            if(english)SetDlgItemTextW(dlg,110+k,labels[k]);
            CheckDlgButton(dlg,110+k,*choices[k]=="pause"?BST_CHECKED:BST_UNCHECKED);
        }
        CheckDlgButton(dlg,115,draft.restartAfterLockScreen?BST_CHECKED:BST_UNCHECKED);
        auto add=[&](int id,const wchar_t* label){
            SendDlgItemMessageW(dlg,id,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(label));
        };
        add(120,english?L"Screen coverage":L"屏幕覆盖检测");
        add(120,english?L"Foreground window":L"前台窗口");
        add(120,english?L"All windows":L"全部窗口");
        add(121,english?L"Each display separately":L"各屏幕独立暂停");
        add(121,english?L"All displays together":L"所有屏幕一起暂停");
        SendDlgItemMessageW(dlg,120,CB_SETCURSEL,draft.algorithm=="grid"?0:draft.algorithm=="foreground"?1:2,0);
        SendDlgItemMessageW(dlg,121,CB_SETCURSEL,draft.displayPausePolicy=="all"?1:0,0);
    }
    static INT_PTR CALLBACK Proc(HWND dlg,UINT msg,WPARAM wp,LPARAM lp) {
        if(msg==WM_INITDIALOG){
            SetWindowLongPtrW(dlg,DWLP_USER,lp);
            reinterpret_cast<WallpaperPerformanceDialog*>(lp)->Populate(dlg);
            return TRUE;
        }
        if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){
            EndDialog(dlg,IDCANCEL);return TRUE;
        }
        if(msg!=WM_COMMAND || LOWORD(wp)!=IDOK)return FALSE;
        auto& value=reinterpret_cast<WallpaperPerformanceDialog*>(GetWindowLongPtrW(dlg,DWLP_USER))->draft;
        const auto mode=SendDlgItemMessageW(dlg,120,CB_GETCURSEL,0,0);
        const auto displays=SendDlgItemMessageW(dlg,121,CB_GETCURSEL,0,0);
        if(mode<0||mode>2||displays<0||displays>1)return TRUE;
        auto rule=[&](int id){return IsDlgButtonChecked(dlg,id)==BST_CHECKED?"pause":"ignore";};
        value.fullscreenBehavior=rule(110);value.focusBehavior=rule(111);
        value.batteryBehavior=rule(112);value.powerSaverBehavior=rule(113);
        value.remoteDesktopBehavior=rule(114);
        value.restartAfterLockScreen=IsDlgButtonChecked(dlg,115)==BST_CHECKED;
        value.algorithm=mode==0?"grid":mode==1?"foreground":"all";
        value.displayPausePolicy=displays?"all":"per-display";
        EndDialog(dlg,IDOK);return TRUE;
    }
public:
    WallpaperPerformanceDialog(const Policy& value,bool en):draft(value),english(en){}
    std::optional<Policy> Show(HINSTANCE instance, HWND owner) {
        const auto result=DialogBoxParamW(instance,MAKEINTRESOURCEW(6200),owner,Proc,reinterpret_cast<LPARAM>(this));
        if(title){DeleteObject(title);title=nullptr;}
        if(result==IDOK && application_settings::IsValidPerformanceSettings(draft))return draft;
        return {};
    }
};
}
