#include "platform/windows/wallpaper_performance.h"
#include "platform/windows/material/wallpaper_texture.h"
#include "platform/windows/material/material_api.h"
#include "platform/windows/minimize_animation/dock_genie_renderer.h"
#include "platform/windows/minimize_animation/dock_genie_packet.h"
#include <iostream>
#include <cassert>
#include <psapi.h>
using namespace lume::platform::windows;
using namespace Microsoft::WRL;
using namespace dock_genie;
using namespace lume_glass;
static int action;
void CALLBACK Drive(HWND,UINT,UINT_PTR timer,DWORD) {
    HWND dlg=GetActiveWindow();
    if(!dlg || !GetDlgItem(dlg,121)) return;
    KillTimer(nullptr,timer);
    assert(SendDlgItemMessageW(dlg,120,CB_GETCOUNT,0,0)==3);
    assert(IsDlgButtonChecked(dlg,110)==BST_CHECKED);
    assert(IsDlgButtonChecked(dlg,112)==BST_UNCHECKED);
    CheckDlgButton(dlg,112,BST_CHECKED);
    CheckDlgButton(dlg,115,BST_CHECKED);
    SendDlgItemMessageW(dlg,120,CB_SETCURSEL,1,0);
    SendDlgItemMessageW(dlg,121,CB_SETCURSEL,1,0);
    SendMessageW(dlg,WM_COMMAND,action,0);
}
void Panel(){
    const auto app=LoadLibraryExW(L"CoveDesktop.exe",nullptr,LOAD_LIBRARY_AS_DATAFILE|LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    assert(app);
    for(int i=0;i<2;i++){
        action=i?IDOK:IDCANCEL;
        assert(SetTimer(nullptr,0,60,Drive));
        const auto v=WallpaperPerformanceDialog({},i==1).Show(app,nullptr);
        if(!i){assert(!v);continue;}
        assert(v&&v->batteryBehavior=="pause"&&v->focusBehavior=="ignore"&&v->fullscreenBehavior=="pause");
        assert(v->displayPausePolicy=="all"&&v->algorithm=="foreground"&&v->restartAfterLockScreen);
    }
    FreeLibrary(app);
    PROCESS_MEMORY_COUNTERS_EX x{};x.cb=sizeof(x);
    GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&x),sizeof(x));
    std::cout<<"Panel OK, harness working set after close "<<x.WorkingSetSize/1024<<" KiB\n";
}
void Material(){
    const RECT r{0,0,220,140};
    const wchar_t* file=L"ui\\assets\\cove\\pulse.jpg";
    assert(GetFileAttributesW(file)!=INVALID_FILE_ATTRIBUTES);
    auto dll=LoadLibraryW(L".\\LumeGlass.dll");
    assert(dll);
    auto fade=reinterpret_cast<LumeMaterialFadeWallpaperFn>(GetProcAddress(dll,"LumeMaterialFadeWallpaper"));
    assert(fade && !fade(nullptr,file,1,250) && fade(&r,file,1,250) && fade(&r,nullptr,0,0));
    FreeLibrary(dll);
    ComPtr<ID3D11Device> gpu;
    assert(SUCCEEDED(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,&gpu,nullptr,nullptr)));
    WallpaperCache cache;
    assert(cache.SetWallpaper(&r,file,true));
    auto old=cache.Acquire(gpu.Get(),r,r);
    assert(old && old->FadeProgress()==1.f);
    std::weak_ptr<WallpaperCache::Frame> weak=old;
    assert(cache.SetWallpaper(&r,file,false,260));
    auto next=cache.Acquire(gpu.Get(),r,r);
    assert(next && next!=old && !cache.Current(old,r,r) && cache.Current(next,r,r));
    BOOL enabled=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0);
    auto first=next->FadeProgress();Sleep(120);
    auto mid=next->FadeProgress();Sleep(180);
    assert((enabled? (first<mid && mid<1.f):first==1.f) && next->FadeProgress()==1.f);
    old.reset();assert(weak.expired());
    std::cout<<"Glass OK "<<first<<" -> "<<mid<<" -> "<<next->FadeProgress()<<"\n";
}
void MotionTest(){
    minimize_detail::SharedControl state{};
    state.dockOnly=state.enabled=1;state.durationMs=260;
    state.processes[0].pid=GetCurrentProcessId();state.processes[0].entries=1;
    Renderer renderer;
    assert(renderer.Start(state));
    const auto source=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,240,144,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
    assert(source);
    auto recv=static_cast<HWND>(LongToHandle(state.rendererWindow));
    std::vector<unsigned char> bytes(sizeof(Packet)+240*144*4,255);
    COPYDATASTRUCT data{SnapshotMessage,static_cast<DWORD>(bytes.size()),bytes.data()};
    const LONG x=GetSystemMetrics(SM_XVIRTUALSCREEN)-400;
    for(auto kind:{Motion::Minimize,Motion::Restore,Motion::Launch,Motion::Close,Motion::Zoom}){
        Packet packet{{x,50,x+240,194},{x+100,260,x+144,304},0,kind};
        memcpy(bytes.data(),&packet,sizeof(packet));
        assert(SendMessageW(recv,WM_COPYDATA,reinterpret_cast<WPARAM>(source),reinterpret_cast<LPARAM>(&data)));
        auto start=GetTickCount64();
        while(renderer.Playing()&&GetTickCount64()-start<1200){renderer.Frame();Sleep(9);}
        assert(!renderer.Playing());
    }
    assert(state.dockCompleted==5 && state.dockFrames>10);
    auto start=GetTickCount64();bool trimmed=false;
    while(!trimmed&&GetTickCount64()-start<6300){
        MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
            if(msg.hwnd==recv&&msg.message==WM_TIMER)trimmed=true;
            DispatchMessageW(&msg);
        }
        Sleep(30);
    }
    assert(trimmed);DestroyWindow(source);
    std::cout<<"Animations OK "<<state.dockCompleted<<" completed, "<<state.dockFrames<<" frames, idle timer fired\n";
}
int main(){
    std::cout<<std::unitbuf;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    Panel();Material();MotionTest();
    CoUninitialize();
}