#pragma once
#include "core/organizer/file_categories.h"
#include "core/settings/file_store.h"
#include "vendor/nlohmann/json.hpp"
#include <set>

namespace lume::organizer {
// An optional sibling of the organizer preferences. The old organizer file
// remains usable even by a build that knows nothing about manual categories.
class CategoryStore {
    settings::IFileStore& files_;
    std::string path_;
    TextKey normalize_;
    static constexpr size_t MaxBytes=4*1024*1024;
    static constexpr std::array<const char*,static_cast<size_t>(Category::Count)> BuiltinNames{
        "all","folder","picture","document","table","slides","media","code","archive","installer","shortcut",
        "ai","developer","shop","design","office","chat","browser","entertainment","games","finance","utilities","other"};
    static std::string Key(const CategoryKey& k){
        if(!k.id.empty())return k.id;
        return BuiltinNames.at(static_cast<size_t>(k.kind));
    }
    static CategoryKey Parse(const std::string& name){
        for(size_t i=0;i<BuiltinNames.size();++i)
            if(name==BuiltinNames[i])return static_cast<Category>(i);
        return CategoryKey::Custom(name);
    }
    bool Decode(const std::string& raw,ManualCategories& output)const{
        try{
            const auto root=nlohmann::json::parse(raw);
            if(!root.is_object()||root.at("version")!=1||!root.at("groups").is_array()||
               !root.at("assigned").is_object())return false;
            ManualCategories candidate(value.role);
            std::set<std::string> seen,names;
            for(const auto& row:root.at("groups")){
                const auto id=row.at("id").get<std::string>(),title=row.at("name").get<std::string>();
                if(!ValidId(id)||!seen.insert(id).second||SanitizeTitle(title)!=title||
                   !names.insert(normalize_(title)).second)return false;
                candidate.groups.push_back({id,title});
            }
            for(const auto& entry:root.at("assigned").items()){
                const auto type=Parse(entry.value().get<std::string>());
                if(!ValidId(entry.key())||!candidate.Contains(type))return false;
                candidate.assigned.emplace(entry.key(),type);
            }
            output=std::move(candidate);return true;
        }catch(...){return false;}
    }
    bool Replace(const std::string& target,const std::string& contents){
        const auto tmp=target+".tmp";
        if(files_.Write(tmp,contents)&&files_.Rename(tmp,target))return true;
        files_.Remove(tmp);return false;
    }
public:
    ManualCategories value;
    CategoryStore(settings::IFileStore& files,const std::string& organizerPath,TextKey normalize,
                  DesktopRole role=DesktopRole::Applications)
        :files_(files),path_(organizerPath),normalize_(std::move(normalize)),value(role){
        if(path_.empty())return;
        const auto pos=path_.find_last_of("\\/")+1;
        // Keep the v07 app file intact even when a user gives file groups the same names.
        const bool fileGroups=role==DesktopRole::Files;
        if(path_.substr(pos)=="organizer-preferences.json")
            path_.replace(pos,std::string::npos,fileGroups?"organizer-file-categories.json":"organizer-categories.json");
        else path_+=fileGroups?".file-categories.json":".categories.json";
        std::string raw;
        if(files_.ReadBounded(path_,MaxBytes,raw)&&Decode(raw,value))return;
        if(files_.ReadBounded(path_+".bak",MaxBytes,raw))Decode(raw,value);
    }
    bool Save(ManualCategories next,const State& state){
        if(path_.empty()||next.role!=value.role)return false;
        try{
            std::set<std::string> live;
            for(const auto& c:state.collections)if(c.desktopRole==next.role)
                for(const auto& item:c.items)live.insert(item.id);
            nlohmann::json groups=nlohmann::json::array(),assigned=nlohmann::json::object();
            for(const auto& g:next.groups)groups.push_back({{"id",g.id},{"name",g.name}});
            for(const auto& pair:next.assigned)if(live.count(pair.first))assigned[pair.first]=Key(pair.second);
            const auto raw=nlohmann::json{{"version",1},{"groups",groups},{"assigned",assigned}}.dump();
            ManualCategories checked,prior;
            if(raw.size()>MaxBytes||!Decode(raw,checked))return false;
            if(files_.Exists(path_)){
                std::string original;
                if(!files_.ReadBounded(path_,MaxBytes,original))return false;
                if(Decode(original,prior)){
                    if(original==raw){value=std::move(checked);return true;}
                    if(!Replace(path_+".bak",original))return false;
                }else{
                    std::string backup;
                    if(!files_.ReadBounded(path_+".bak",MaxBytes,backup)||!Decode(backup,prior))return false;
                }
            }
            if(!Replace(path_,raw))return false;
            value=std::move(checked);return true;
        }catch(...){return false;}
    }
};
}
