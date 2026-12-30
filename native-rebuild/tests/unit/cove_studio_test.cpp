#include "core/ui/wallpaper_page_protocol.h"
#include "core/wallpaper/library.h"
#include <filesystem>
#include <iostream>
namespace fs=std::filesystem;
int main(int argc,char** argv){
    if(argc!=2||!fs::create_directory(argv[1]))return 1;
    auto message=lume::ui::ParseWallpaperPageJson(LR"({"version":1,"scope":"wallpaper","action":"studio","id":"lake","display":"2"})");
    if(!message||message->display!=2||message->id!="lake")return 2;
    if(lume::ui::ParseWallpaperPageJson(LR"({"version":1,"scope":"wallpaper","action":"studio","id":"../x","display":"2"})"))return 3;
    if(!lume::ui::ParseWallpaperPageJson(LR"({"version":1,"scope":"wallpaper","action":"importFolder"})"))return 4;
    lume::wallpaper::Library library(argv[1]);
    if(!library.Load().ok)return 5;
    auto file=library.ImportStudio("native-rebuild/ui/assets/cove/lake.jpg","lake","镜湖",nullptr);
    if(!file.ok||!library.Load().ok||!library.ResolvePlayablePath(file.id).ok)return 6;
    if(!library.ImportStudio("native-rebuild/ui/assets/cove/lake.jpg","lake","镜湖",nullptr).ok||library.Items().size()!=1)return 7;
    if(lume::ui::ParseWallpaperPageJson(LR"({"version":1,"scope":"wallpaper","action":"studio","id":"pulse","display":"2"})"))return 8;
    return 0;
}
