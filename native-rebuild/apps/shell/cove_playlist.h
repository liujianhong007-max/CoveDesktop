#pragma once
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <map>
#include <random>
#include <vector>
#include "vendor/nlohmann/json.hpp"

namespace lume::shell {
class CovePlaylist {
    using Json=nlohmann::json;
    using Path=std::filesystem::path;
public:
    struct List {
        std::vector<std::string> ids;
        int mode=0,minutes=30,fade=350;
        bool shuffle=false;
        ULONGLONG due=0;
        void Schedule(ULONGLONG now,bool starting=false){
            due=ids.empty()?0:mode==1?now+60000ULL*minutes:mode==2&&starting?now+10000:0;
        }
        std::string Next(const Json& library,const std::string& current)const{
            std::vector<std::string> matches;
            const auto pos=std::find(ids.begin(),ids.end(),current);
            const auto start=pos==ids.end()?size_t(0):size_t(pos-ids.begin()+1);
            for(size_t i=0;i<ids.size();++i){
                const auto& id=ids[(i+start)%ids.size()];
                if(id==current)continue;
                const auto ok=std::any_of(library.begin(),library.end(),[&](const Json& j){
                    return j.value("id","")==id&&!j.value("missing",true);
                });
                if(ok){if(!shuffle)return id;matches.push_back(id);}
            }
            if(matches.empty())return {};
            static thread_local std::mt19937 rng(static_cast<unsigned>(GetTickCount64()));
            return matches[std::uniform_int_distribution<size_t>(0,matches.size()-1)(rng)];
        }
    };
    std::map<std::string,List> screens;
    Path path;
    bool readable=true;
    explicit CovePlaylist(const std::string& settings){
        if(settings.empty())return;
        try{
            path=std::filesystem::u8path(settings).parent_path()/L"wallpaper-playlists.json";
            if(!std::filesystem::exists(path))return;
            if(std::filesystem::file_size(path)>2097152)throw 0;
            std::ifstream in(path);Json data;in>>data;
            if(!data.is_object())throw 0;
            for(auto it=data.begin();it!=data.end();++it){
                const auto& j=it.value();
                auto& r=screens[it.key()];
                r.ids=j.at("ids").get<std::vector<std::string>>();
                r.minutes=std::clamp(j.value("minutes",30),1,1440);
                r.mode=std::clamp(j.value("mode",0),0,2);
                r.fade=std::clamp(j.value("fade",350),0,3000);
                r.shuffle=j.value("shuffle",false);
                if(r.ids.size()>1024||it.key()!=std::to_string(std::stoull(it.key())))throw 0;
                r.Schedule(GetTickCount64(),true);
            }
        }catch(...){screens.clear();readable=false;}
    }
    bool Save(const std::string& id,List updated){
        if(!readable||path.empty()||updated.ids.size()>1024)return false;
        try{
            updated.Schedule(GetTickCount64());
            auto next=screens;next[id]=std::move(updated);
            Json data=Json::object();
            for(const auto& [key,r]:next)data[key]={{"ids",r.ids},{"mode",r.mode},{"minutes",r.minutes},{"fade",r.fade},{"shuffle",r.shuffle}};
            const auto bytes=data.dump();
            if(bytes.size()>2097152)return false;
            const Path temp=path.wstring()+L".tmp";
            std::ofstream stream(temp,std::ios::binary|std::ios::trunc);
            stream<<bytes;stream.close();
            if(!stream||!MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return false;
            screens.swap(next);return true;
        }catch(...){return false;}
    }
    // The index can only point to a single still inside the local frames directory.
    static std::map<std::string,std::wstring> Posters(const std::string& root,const Json& library){
        std::map<std::string,std::wstring> posters;
        if(root.empty())return posters;
        const Path base=std::filesystem::u8path(root);
        const std::string prefix="https://lume-wallpaper.local/";
        for(const auto& item:library){
            const auto url=item.value("url","");
            if(item.value("kind","")!="image"||url.rfind(prefix,0)!=0)continue;
            auto file=std::filesystem::u8path(url.substr(prefix.size()));
            if(!file.empty()&&file==file.filename()&&file.wstring().find(L':')==std::wstring::npos)
                posters[item.value("id","")]=L"file:"+(base/L"media"/file).wstring();
        }
        std::ifstream input(base/L"frames"/L"frames.json");
        if(input)try{
            Json index;input>>index;
            for(const auto& item:index){
                const auto key=item.value("key","");
                auto file=std::filesystem::u8path(item.value("image","")).filename();
                if(file.extension()==L".jpg"&&file.wstring().find(L':')==std::wstring::npos)
                    posters[key.substr(0,key.find('|'))]=L"file:"+(base/L"frames"/file).wstring();
            }
        }catch(...){}
        return posters;
    }
};
}
