#include "core/ui/wallpaper_page_protocol.h"
#include "core/wallpaper/library.h"
#include "platform/windows/wallpaper/live_scene.h"
#include <filesystem>
#include <iostream>
namespace fs=std::filesystem;
namespace live=lume::platform::windows::live;
int main(int argc,char** argv){
    if(argc!=2||!fs::create_directory(argv[1]))return 1;
    auto message=lume::ui::ParseWallpaperPageJson(LR"({"version":1,"scope":"wallpaper","action":"studio","id":"pulse","display":"2"})");
    if(!message||message->display!=2||message->id!="pulse")return 2;
    if(lume::ui::ParseWallpaperPageJson(LR"({"version":1,"scope":"wallpaper","action":"studio","id":"../x","display":"2"})"))return 3;
    if(!lume::ui::ParseWallpaperPageJson(LR"({"version":1,"scope":"wallpaper","action":"importFolder"})"))return 4;
    lume::wallpaper::Library library(argv[1]);
    if(!library.Load().ok)return 5;
    auto file=library.ImportStudio("native-rebuild/ui/assets/cove/pulse.jpg","pulse","流萤频谱",nullptr);
    if(!file.ok||!library.Load().ok||!library.ResolvePlayablePath(file.id).ok)return 6;
    if(!library.ImportStudio("native-rebuild/ui/assets/cove/pulse.jpg","pulse","流萤频谱",nullptr).ok||library.Items().size()!=1)return 7;
    CoInitializeEx(nullptr,COINIT_MULTITHREADED);
    HWND window=CreateWindowExW(0,L"STATIC",L"",WS_POPUP,0,0,640,360,nullptr,nullptr,nullptr,nullptr);
    if(!window)return 8;
    live::Configure(window,file.path,false);
    auto* scene=live::Get(window);
    if(!scene||scene->mode!=3||!scene->playing)return 9;
    RECT r{0,0,640,360};
    auto dc=GetDC(window);
    if(!scene->Paint(window,dc,r))return 10;
    live::Pause(window,true);
    auto t=scene->phase;
    Sleep(40);
    if(!scene->Paint(window,dc,r)||t!=scene->phase||scene->meter)return 11;
    live::Pause(window,false);
    Sleep(40);
    if(!scene->Paint(window,dc,r)||scene->phase==t)return 12;
    live::Configure(window,"normal.jpg",false);
    if(live::Get(window))return 13;
    ReleaseDC(window,dc);
    DestroyWindow(window);
    CoUninitialize();
    if(!library.Remove(file.id).ok)return 14;
    std::cout<<"PASS: display 2 command, folder, path rejection, local storage/reload, duplicate prevention, native live paint, pause and resume, disposal\n";
}
