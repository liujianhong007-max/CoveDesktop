#include "apps/shell/desktop_application.h"
#include "platform/windows/application_tray.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include "apps/shell/cove_playlist.h"
#include "platform/windows/dynamic_island/domestic_session.h"
#include <tlhelp32.h>
#include <psapi.h>
#include <windowsx.h>
using namespace lume::shell;
namespace fs=std::filesystem;
namespace {
DesktopApplication* app=nullptr;
int step=0;
ULONGLONG managerTestEpoch=0;
bool failed=false,inside=false;
void check(bool value,const char* note){
    if(!value){std::cerr<<"Failed at "<<step<<" "<<note<<"\n";failed=true;}
}
bool native(HWND w){
    wchar_t name[120]{};GetClassNameW(w,name,120);return std::wstring(name)==L"Cove.Native.Manager";
}
bool webProcess(){
    HANDLE snap=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);PROCESSENTRY32W pe{sizeof(pe)};
    bool found=false;
    if(Process32FirstW(snap,&pe))do{
        if(pe.th32ParentProcessID==GetCurrentProcessId()&&!_wcsicmp(pe.szExeFile,L"msedgewebview2.exe"))found=true;
    }while(Process32NextW(snap,&pe));
    CloseHandle(snap);return found;
}
void save(HWND w,int n){
    RECT r{};GetClientRect(w,&r);
    int width=r.right,height=r.bottom;
    BITMAPINFO bi{};bi.bmiHeader={sizeof(BITMAPINFOHEADER),width,height,1,32,BI_RGB};
    auto dc=GetDC(w),mem=CreateCompatibleDC(dc);
    void* pixels=nullptr;
    auto bmp=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!bmp){check(false,"dib");DeleteDC(mem);ReleaseDC(w,dc);return;}
    auto last=SelectObject(mem,bmp);
    SendMessageW(w,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(mem),PRF_CLIENT);GdiFlush();
    const DWORD size=static_cast<DWORD>(width*height*4);
    BITMAPFILEHEADER file{0x4d42,54+size,0,0,54};
    std::ofstream out("panel"+std::to_string(n)+".bmp",std::ios::binary);
    out.write(reinterpret_cast<char*>(&file),14);out.write(reinterpret_cast<char*>(&bi),40);out.write(static_cast<char*>(pixels),size);
    SelectObject(mem,last);DeleteObject(bmp);DeleteDC(mem);ReleaseDC(w,dc);
}
void click(HWND w,int x,int y){
    auto p=MAKELPARAM(MulDiv(x,GetDpiForWindow(w),96),MulDiv(y,GetDpiForWindow(w),96));
    SendMessageW(w,WM_LBUTTONDOWN,MK_LBUTTON,p);SendMessageW(w,WM_LBUTTONUP,0,p);
}
void tick(){
    const auto w=app->ManagerHandle();
    if(failed||GetTickCount64()-managerTestEpoch>28000){check(false,"timeout");app->Exit();return;}
    if(step==17){
        if(!w||native(w)||!app->ManagerReady())return;
        std::cout<<"Advanced loaded\n";++step;PostMessageW(w,WM_CLOSE,0,0);return;
    }
    if(!w||!native(w))return;
    if(step==0)SetWindowPos(w,nullptr,-12000,0,MulDiv(926,GetDpiForWindow(w),96),MulDiv(686,GetDpiForWindow(w),96),SWP_NOACTIVATE|SWP_NOZORDER);
    UpdateWindow(w);
    if(step<=12){
        save(w,step);check(!webProcess(),"unexpected WebView process");
        if(step<12){
            int i=step+1;click(w,85,i==12?648:65+i*43+20+(i>=1?10:0)+(i>=5?10:0));
        }else{
            PROCESS_MEMORY_COUNTERS_EX p{};GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&p),sizeof(p));
            std::cout<<"13 native screens. WS "<<p.WorkingSetSize/1024<<" KiB, no WebView expected\n";
            app->Open(ManagerPage::WidgetGallery);
        }
    }else if(step==13){save(w,13);check(!app->ClockRunning(),"unexpected clock");click(w,785,129);}
    else if(step==14){check(app->ClockRunning(),"clock not enabled");click(w,785,129);}
    else if(step==15){check(!app->ClockRunning(),"clock not disabled");app->Open(ManagerPage::Dock);}
    else if(step==16){click(w,805,34);}
    else if(step==18){save(w,18);SendMessageW(w,WM_CLOSE,0,0);check(!app->ManagerHandle(),"close");app->Open();}
    else if(step==19){
        SetWindowPos(w,nullptr,-12000,0,MulDiv(662,GetDpiForWindow(w),96),MulDiv(484,GetDpiForWindow(w),96),SWP_NOACTIVATE|SWP_NOZORDER);
        save(w,19);app->Exit();
    }
    ++step;
}
void CALLBACK Timer(HWND,UINT,UINT_PTR,DWORD){if(!inside){inside=true;tick();inside=false;}}
}
int main(){
    std::cout<<std::unitbuf;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const auto dir=fs::current_path()/"native-manager-fixture"/std::to_string(GetCurrentProcessId());
    fs::create_directories(dir);
    DesktopApplicationOptions o;o.verification=true;o.verificationOwnsReopen=true;o.verificationNativeManager=true;
    o.clockPreferencesPath=(dir/"clock.json").u8string();
    o.calendarPreferencesPath=(dir/"calendar.json").u8string();
    o.glassSettingsPath=(dir/"glass.json").u8string();
    o.applicationSettings.preferencesPath=(dir/"app.json").u8string();
    o.wallpaperOptions.root=(dir/"wallpapers").u8string();
    {
        using lume::platform::windows::DomesticSession;
        for(auto player:{L"C:\\Music\\CloudMusic.exe",L"QQMusic.exe",L"kugou",L"kwmusic",L"Soda Music.exe",L"WeSing",L"Bodian"})
            check(DomesticSession(player)!=nullptr,"domestic session alias");
        check(!DomesticSession(L"browser.exe")&&!DomesticSession(L"qqmusic.exe.bak"),"unrelated sessions ignored");
        CovePlaylist source(o.glassSettingsPath);
        CovePlaylist::List first;first.ids={"x","missing","y","z"};first.mode=1;first.minutes=5;
        auto second=first;second.mode=2;second.shuffle=true;second.ids={"x","y"};
        check(source.Save("12",first)&&source.Save("13",second),"save distinct queues");
        CovePlaylist again(o.glassSettingsPath);
        const auto library=nlohmann::json::parse(R"([{"id":"x","missing":false},{"id":"missing","missing":true},{"id":"y","missing":false},{"id":"z","missing":false}])");
        auto one=again.screens.at("12"),two=again.screens.at("13");
        check(one.Next(library,"x")=="y"&&one.Next(library,"z")=="x"&&two.Next(library,"x")=="y","missing, wrap and shuffle");
        check(one.due>two.due&&two.due>0&&two.shuffle&&!one.shuffle,"startup/timer independent");
        two.Schedule(900);one.Schedule(900);
        check(two.due==0&&one.due==300900,"startup once and timing");
    }
    DesktopApplication instance(GetModuleHandleW(nullptr),std::move(o));app=&instance;
    managerTestEpoch=GetTickCount64();auto timer=SetTimer(nullptr,0,330,Timer);
    auto result=instance.Run();KillTimer(nullptr,timer);
    std::cout<<"step "<<step<<" exit "<<result<<"\n";
    return failed||step!=20||result!=0?1:0;
}