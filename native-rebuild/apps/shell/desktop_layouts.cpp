#include "apps/shell/desktop_layouts.h"
#include "platform/windows/local_settings_file_store.h"
#include "vendor/nlohmann/json.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <vector>

namespace lume::shell {
namespace {
using Json=nlohmann::json;
using Layout=std::map<std::string,DesktopRect>;
using Files=platform::windows::LocalSettingsFileStore;
constexpr size_t MaxCustom=10;
struct Plan {std::string id,name;Layout bounds;};
struct Catalog {Plan original;std::vector<Plan> custom;Layout undo;};
struct Template {const char* id;Layout bounds;};

// Design grid in DIPs, with room above for the island and below for the Dock.
const std::vector<Template>& Designs(){
    static const std::vector<Template> designs{
        {"desk",{
            {"organizer",{48,96,840,720}},{"todayTodo",{48,836,620,200}},{"performance",{688,836,200,200}},
            {"countdown",{48,1056,410,176}},{"pomodoro",{478,1056,410,176}},
            {"clock",{1852,96,220,220}},{"weather",{2092,96,420,220}},
            {"calendar",{1852,336,660,376}},{"almanac",{1852,732,660,190}},
            {"music",{1852,942,660,290}},{"spectrum",{928,1072,884,160}}
        }},
        {"journal",{
            {"calendar",{48,96,700,416}},{"todayTodo",{48,532,700,240}},{"almanac",{48,792,700,212}},
            {"countdown",{48,1024,340,208}},{"pomodoro",{408,1024,340,208}},
            {"weather",{768,96,500,252}},{"clock",{1288,96,252,252}},{"performance",{1560,96,232,232}},
            {"music",{1812,96,700,232}},{"spectrum",{1812,348,700,144}},{"organizer",{1812,512,700,720}}
        }},
        {"stage",{
            {"music",{920,96,720,284}},{"spectrum",{804,1040,952,192}},
            {"weather",{48,96,412,216}},{"clock",{480,96,216,216}},
            {"calendar",{48,332,648,344}},{"almanac",{48,696,648,184}},{"todayTodo",{48,900,648,332}},
            {"organizer",{1832,96,680,720}},{"performance",{1832,836,336,336}},
            {"countdown",{2188,836,324,158}},{"pomodoro",{2188,1014,324,158}}
        }},
        {"gallery",{
            {"performance",{48,96,196,196}},{"music",{264,96,520,196}},{"clock",{804,96,196,196}},
            {"weather",{1020,96,408,196}},{"todayTodo",{1448,96,444,196}},
            {"calendar",{1912,96,600,308}},{"almanac",{1912,424,600,188}},
            {"organizer",{48,312,520,668}},{"spectrum",{48,1000,520,172}},
            {"countdown",{2096,632,416,172}},{"pomodoro",{2096,824,416,172}}
        }}
    };
    return designs;
}
bool ValidName(const std::string& s){
    return !s.empty()&&s.size()<=72&&s.find_first_not_of(' ')!=std::string::npos&&
        std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32;})&&
        std::count_if(s.begin(),s.end(),[](unsigned char c){return (c&0xc0)!=0x80;})<=18;
}
bool ValidRect(DesktopRect r){
    return r.x>=-65536&&r.x<=65536&&r.y>=-65536&&r.y<=65536&&r.w>0&&r.w<=4096&&r.h>0&&r.h<=4096;
}
Json Encode(const Layout& bounds){
    Json result=Json::object();
    for(const auto& [key,r]:bounds)result[key]={r.x,r.y,r.w,r.h};
    return result;
}
bool Decode(const Json& value,Layout& out){
    if(!value.is_object()||value.size()>13)return false;
    for(auto it=value.begin();it!=value.end();++it){
        const auto& a=it.value();
        if(!a.is_array()||a.size()!=4||(!Designs().front().bounds.count(it.key())&&it.key()!="moments"&&it.key()!="garden"))return false;
        for(const auto& n:a)if(!n.is_number_integer()||n < -65536||n > 65536)return false;
        DesktopRect r{a[0].get<int>(),a[1].get<int>(),a[2].get<int>(),a[3].get<int>()};
        if(!ValidRect(r))return false;
        out.emplace(it.key(),r);
    }
    return true;
}
bool Load(const std::string& path,Catalog& catalog){
    Files files;
    std::string text;
    if(!files.ReadBounded(path,65536,text))return false;
    const auto doc=Json::parse(text,nullptr,false);
    if(!doc.is_object()||!doc.contains("version")||doc["version"]!=1||!doc.contains("original")||
       !Decode(doc["original"],catalog.original.bounds)||catalog.original.bounds.empty()||
       !doc.contains("undo")||!Decode(doc["undo"],catalog.undo)||!doc.contains("custom")||
       !doc["custom"].is_array()||doc["custom"].size()>MaxCustom)return false;
    for(const auto& item:doc["custom"]){
        if(!item.is_object()||!item.contains("name")||!item["name"].is_string()||
           !item.contains("id")||!item["id"].is_number_unsigned()||item["id"]>=MaxCustom||!item.contains("bounds"))return false;
        Plan p{"user"+item["id"].dump(),item["name"].get<std::string>(),{}};
        if(!ValidName(p.name)||!Decode(item["bounds"],p.bounds)||p.bounds.empty())return false;
        for(const auto& other:catalog.custom)if(p.id==other.id)return false;
        catalog.custom.push_back(std::move(p));
    }
    return true;
}
bool Save(const std::string& path,const Catalog& catalog){
    Json doc{{"version",1},{"original",Encode(catalog.original.bounds)},{"undo",Encode(catalog.undo)},{"custom",Json::array()}};
    for(const auto& p:catalog.custom)doc["custom"].push_back({{"id",p.id.back()-'0'},{"name",p.name},{"bounds",Encode(p.bounds)}});
    Files files;
    const auto tmp=path+".tmp";
    if(files.Write(tmp,doc.dump(2))&&files.Rename(tmp,path))return true;
    files.Remove(tmp);
    return false;
}
Layout ReadCurrent(const DesktopSurface& surface){
    Layout live;
    for(const auto& [key,target]:surface.targets){
        const auto r=target.read();
        if(!ValidRect(r))return {};
        live.emplace(key,r);
    }
    return live;
}
std::vector<Plan> Plans(const DesktopSurface& s,const Catalog& data){
    std::vector<Plan> items{data.original};
    const bool garden=s.targets.count("garden")!=0;
    const double scale=std::min({1.,s.width*96./s.dpi/2560.,s.height*96./s.dpi/1440.});
    if(garden&&!items.front().bounds.count("garden"))
        items.front().bounds["garden"]={MulDiv(980,s.width,2560),MulDiv(1036,s.height,1440),600,192};
    for(const auto& design:Designs()){
        Plan plan{design.id,{},{}};
        for(const auto& [key,b]:design.bounds){
            // Scale origins independently; keep square widgets square on ultrawides.
            plan.bounds[key]={MulDiv(b.x,s.width,2560),MulDiv(b.y,s.height,1440),
                static_cast<int>(std::lround(b.w*scale)),static_cast<int>(std::lround(b.h*scale))};
        }
        if(garden){
            const int top=plan.id=="desk"?96:plan.id=="stage"?404:1036;
            plan.bounds["garden"]={MulDiv(980,s.width,2560),MulDiv(top,s.height,1440),600,192};
        }
        items.push_back(std::move(plan));
    }
    items.insert(items.end(),data.custom.begin(),data.custom.end());
    return items;
}
bool Matches(const Layout& live,const Layout& plan){
    bool matched=false;
    for(const auto& [key,r]:live){
        const auto it=plan.find(key);
        if(it==plan.end())continue;
        if(!(r==it->second))return false;
        matched=true;
    }
    return matched;
}
bool Fits(const DesktopSurface& s,const Layout& before,const Layout& desired){
    bool any=false;
    for(const auto& [key,r]:desired){
        if(!before.count(key))continue;
        any=true;
        if(!ValidRect(r)||r.x<0||r.y<0||r.x+MulDiv(r.w,s.dpi,96)>s.width||r.y+MulDiv(r.h,s.dpi,96)>s.height)return false;
    }
    return any;
}
bool Move(const DesktopSurface& s,const Layout& desired){
    for(const auto& [key,r]:desired){
        const auto it=s.targets.find(key);
        if(it==s.targets.end()||it->second.read()==r)continue;
        if(!it->second.place(r)||!(it->second.read()==r))return false;
    }
    return true;
}
bool Restore(const DesktopSurface& s,const Layout& before){
    for(const auto& [key,r]:before){
        const auto& target=s.targets.at(key);
        if(!(target.read()==r))target.place(r);
    }
    return ReadCurrent(s)==before;
}
Json Preview(const DesktopSurface& s,const Plan& p){
    Json rects=Json::array();
    for(const auto& [key,r]:p.bounds){
        rects.push_back({MulDiv(r.x,2560,s.width),MulDiv(r.y,1440,s.height),
            MulDiv(MulDiv(r.w,s.dpi,96),2560,s.width),MulDiv(MulDiv(r.h,s.dpi,96),1440,s.height),key});
    }
    return {{"id",p.id},{"name",p.name},{"rects",std::move(rects)}};
}
std::string Field(const Json& msg,const char* key){
    const auto it=msg.find(key);
    return it!=msg.end()&&it->is_string()?it->get<std::string>():std::string{};
}
std::string Execute(const Json& msg,const std::string& path,const DesktopSurface& s,Catalog& data,const Layout& live){
    const auto op=Field(msg,"op"),id=Field(msg,"id");
    if(op=="snapshot"&&msg.size()==4)return "ready";
    Catalog next=data;
    if(op=="save"&&msg.size()==5){
        const auto name=Field(msg,"name");
        if(!ValidName(name))return "invalid";
        if(next.custom.size()>=MaxCustom)return "full";
        for(const auto& p:next.custom)if(p.name==name)return "duplicate";
        std::string slot;
        for(size_t n=0;n<MaxCustom;++n){
            slot="user"+std::to_string(n);
            if(std::none_of(next.custom.begin(),next.custom.end(),[&](const auto& p){return p.id==slot;}))break;
        }
        next.custom.push_back({slot,name,live});
    }else if(op=="remove"&&msg.size()==5){
        const auto it=std::find_if(next.custom.begin(),next.custom.end(),[&](const auto& p){return p.id==id;});
        if(it==next.custom.end())return "invalid";
        next.custom.erase(it);
    }else if((op=="undo"&&msg.size()==4)||(op=="apply"&&msg.size()==5)){
        Layout desired;
        if(op=="undo")desired=data.undo;
        else for(const auto& p:Plans(s,data))if(p.id==id)desired=p.bounds;
        if(!Fits(s,live,desired))return "fit";
        if(Matches(live,desired))return "applied";
        next.undo=live;
        if(!Move(s,desired))return Restore(s,live)?"blocked":"rollback";
        if(!Save(path,next))return Restore(s,live)?"storage":"rollback";
        data=std::move(next);
        return op=="undo"?"undone":"applied";
    }else return "invalid";
    if(!Save(path,next))return "storage";
    data=std::move(next);
    return op=="save"?"saved":"removed";
}
} // namespace

std::optional<std::wstring> DesktopLayoutReply(std::wstring_view raw,const std::string& glassPath,
                                               const std::function<DesktopSurface()>& surface){
    if(raw.size()>512||raw.find(L"desktopLayouts")==std::wstring_view::npos)return {};
    const auto msg=Json::parse(raw,nullptr,false);
    if(!msg.is_object()||Field(msg,"scope")!="glass-settings"||Field(msg,"action")!="desktopLayouts"||
       !msg.contains("version")||msg["version"]!=1)return {};
    Json reply{{"version",1},{"type","desktop-layouts-state"},{"active",""},{"items",Json::array()},{"canUndo",false},{"result","storage"}};
    const auto s=surface();
    const auto live=ReadCurrent(s);
    if(live.empty()||s.width<=0||s.height<=0||s.dpi<=0)reply["result"]="empty";
    else if(!glassPath.empty()){
        const auto path=(std::filesystem::u8path(glassPath).parent_path()/L"desktop-layouts.json").u8string();
        Catalog data{{"original",{},live},{},{}};
        const bool exists=Files{}.Exists(path);
        if(exists)data.original.bounds.clear();
        if(exists?Load(path,data):Save(path,data)){
            reply["result"]=Execute(msg,path,s,data,live);
            const auto current=ReadCurrent(s);
            reply["canUndo"]=!data.undo.empty()&&!Matches(current,data.undo);
            for(const auto& plan:Plans(s,data)){
                reply["items"].push_back(Preview(s,plan));
                if(Matches(current,plan.bounds)&&(reply["active"]==""||plan.id==Field(msg,"id")||reply["result"]=="saved"))
                    reply["active"]=plan.id;
            }
        }
    }
    const auto encoded=reply.dump(-1,' ',true);
    return std::wstring(encoded.begin(),encoded.end());
}
} // namespace lume::shell
