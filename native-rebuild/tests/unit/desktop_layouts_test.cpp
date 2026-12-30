#include "apps/shell/desktop_layouts.h"
#include "platform/windows/local_settings_file_store.h"
#include "vendor/nlohmann/json.hpp"
#include <windows.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace lume::shell;
using Json=nlohmann::json;
void Check(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
void Exercise(){
    const auto root=std::filesystem::temp_directory_path()/("Cove-layouts-"+std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
    Check(std::filesystem::create_directory(root),"test directory");
    const auto glass=(root/L"glass-settings.json").u8string();
    const auto file=(root/L"desktop-layouts.json").u8string();
    std::map<std::string,DesktopRect> live;
    DesktopSurface surface{3840,2160,144,{}};
    bool fail=false;
    int calls=0;
    for(const std::string name:{"clock","weather","calendar","almanac","music","spectrum","todayTodo","performance","organizer","countdown","pomodoro"}){
        live[name]={112,154,320,182};
        surface.targets.emplace(name,DesktopLayoutTarget{[&,name]{return live.at(name);},[&,name](DesktopRect r){
            ++calls;
            if(fail&&name=="music")return false;
            live[name]=r;return true;
        }});
    }
    auto request=[&](std::string op,std::string key="",std::string value=""){
        Json msg{{"scope","glass-settings"},{"version",1},{"action","desktopLayouts"},{"op",op}};
        if(!key.empty())msg[key]=value;
        auto json=msg.dump(-1,' ',true);
        auto response=DesktopLayoutReply(std::wstring(json.begin(),json.end()),glass,[&]{return surface;});
        Check(response.has_value(),"response");
        return Json::parse(*response);
    };
    const auto initial=live;
    auto result=request("snapshot");
    Check(result["active"]=="original"&&result["items"].size()==5&&calls==0,"capture once");
    Check(request("remove","id","original")["result"]=="invalid","immutable original");
    for(const auto& id:{"desk","journal","stage","gallery"}){
        result=request("apply","id",id);
        Check(result["active"]==id&&result["result"]=="applied"&&result["canUndo"]==true,"activate");
        std::vector<RECT> placed;
        for(const auto& [key,r]:live){
            const RECT box{r.x,r.y,r.x+MulDiv(r.w,144,96),r.y+MulDiv(r.h,144,96)};
            Check(box.left>=60&&box.right<=3780&&box.top>=110&&box.bottom<=1870,"clear menu and dock");
            RECT overlap{};
            for(const auto& other:placed)Check(!IntersectRect(&overlap,&box,&other),"no overlap");
            const RECT middle{1390,760,2460,1490};
            Check(!IntersectRect(&overlap,&box,&middle),"clear wallpaper focus");
            placed.push_back(box);
            Check(r.w>=152&&r.h>=152-8,"minimum extents");
            if(key=="performance"||key=="clock")Check(r.w==r.h,"square");
            if(key=="countdown"||key=="pomodoro")Check(r.w>=320&&r.h>=152,"timer limits");
        }
        const auto switched=live;
        const int before=calls;
        Check(request("apply","id",id)["active"]==id&&calls==before,"idempotent");
        Check(request("undo")["active"]=="original"&&live==initial,"undo across catalog reload");
        Check(request("undo")["active"]==id&&live==switched,"redo");
        Check(request("apply","id","original")["active"]=="original"&&live==initial,"original unchanged");
    }
    fail=true;
    Check(request("apply","id","desk")["result"]=="blocked"&&live==initial,"restore on refusal");
    fail=false;
    live["weather"].x+=133;
    const auto manual=live;
    Check(request("save","name","阅读")["result"]=="saved","unicode name");
    Check(request("save","name","阅读")["result"]=="duplicate","duplicate name");
    Check(request("save","name"," ")["result"]=="invalid","blank name");
    Check(request("apply","id","../user0")["result"]=="fit"&&live==manual,"unknown plan");
    request("apply","id","gallery");
    Check(request("apply","id","user0")["active"]=="user0"&&live==manual,"saved geometry");
    Check(request("remove","id","user0")["items"].size()==5&&live==manual,"delete only saved copy");
    surface.targets.erase("clock");
    const auto clock=live.at("clock");
    Check(request("apply","id","stage")["active"]=="stage"&&live.at("clock")==clock,"skip inactive widgets");
    lume::platform::windows::LocalSettingsFileStore files;
    const auto moved=live;
    Check(files.Write(file,"{"),"corrupt test");
    std::string data;
    Check(request("apply","id","desk")["result"]=="storage"&&live==moved&&files.Read(file,data)&&data=="{","protect broken file");
    files.Remove(file);
    std::filesystem::remove(root);
}
}
int main(){
    try{Exercise();return 0;}
    catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
