#pragma once
#include "core/organizer/organizer_model.h"
#include <array>
#include <algorithm>
#include <initializer_list>
#include <map>
#include <utility>
#include <string_view>

namespace lume::organizer {
// Virtual filters over item indices. The original collection, paths, tab
// relationships and manually arranged order remain the source of truth.
enum class Category : size_t {
    All, Folder, Picture, Document, Table, Slides, Media, Code, Archive, Installer, Shortcut,
    Ai, Developer, Shop, Design, Office, Chat, Browser, Entertainment, Games,
    Finance, Utilities, Other, Count
};
// User categories have stable UUIDs. Their display names are never used
// as keys, so renaming one cannot affect its members or another locale.
struct CategoryKey {
    Category kind=Category::All;
    std::string id;
    CategoryKey(Category type=Category::All):kind(type){}
    static CategoryKey Custom(std::string uuid){
        CategoryKey key;key.id=std::move(uuid);return key;
    }
    bool operator==(const CategoryKey& other)const{return kind==other.kind&&id==other.id;}
    bool operator!=(const CategoryKey& other)const{return !(*this==other);}
};
struct Bucket {CategoryKey type;size_t count;std::string label{};};
inline bool CategoryDestination(DesktopRole role,Category kind){
    if(role==DesktopRole::Files)return (kind>=Category::Folder&&kind<=Category::Shortcut)||kind==Category::Other;
    return role==DesktopRole::Applications&&kind>=Category::Ai&&kind<Category::Count;
}
struct ManualCategories {
    explicit ManualCategories(DesktopRole role=DesktopRole::Applications):role(role){}
    DesktopRole role;
    struct Group {std::string id,name;};
    std::vector<Group> groups;
    std::map<std::string,CategoryKey> assigned;
    bool Contains(const CategoryKey& key)const{
        if(key.id.empty())return CategoryDestination(role,key.kind);
        return std::any_of(groups.begin(),groups.end(),[&](const auto& g){return g.id==key.id;});
    }
    bool SetName(const std::string& id,std::string_view name,const TextKey& normalize){
        const auto title=SanitizeTitle(name);
        if(!ValidId(id)||!title||!normalize)return false;
        const auto canonical=normalize(*title);
        if(canonical.empty())return false;
        for(const auto& g:groups)if(g.id!=id&&normalize(g.name)==canonical)return false;
        for(auto& g:groups)if(g.id==id){g.name=*title;return true;}
        groups.push_back({id,*title});return true;
    }
    void Remove(const std::string& id){
        if(id.empty())return;
        groups.erase(std::remove_if(groups.begin(),groups.end(),[&](const auto& g){return g.id==id;}),groups.end());
        for(auto it=assigned.begin();it!=assigned.end();)
            if(it->second.id==id)it=assigned.erase(it);else ++it;
    }
    bool Assign(const Collection& c,const std::vector<std::string>& ids,const CategoryKey& category){
        if(role==DesktopRole::None||role!=c.desktopRole||ids.empty()||
           (category!=Category::All&&!Contains(category)))return false;
        for(const auto& id:ids)
            if(std::none_of(c.items.begin(),c.items.end(),[&](const auto& item){return item.id==id;}))return false;
        for(const auto& id:ids){
            if(category==Category::All)assigned.erase(id);
            else assigned[id]=category;
        }
        return true;
    }
};
inline Category Categorize(DesktopRole role,const Item& item){
    using C=Category;
    if(role==DesktopRole::None)return C::All;
    if(item.kind==ItemKind::Folder)return C::Folder;
    if(role==DesktopRole::Files){
        if(item.kind==ItemKind::Shortcut)return C::Shortcut;
        const auto dot=item.path.find_last_of('.');
        if(dot==std::string::npos||item.path.size()-dot>12)return C::Other;
        auto ext=item.path.substr(dot+1);
        for(auto& c:ext)if(c>='A'&&c<='Z')c=static_cast<char>(c+32);
        const auto is=[&](std::string_view list){return !ext.empty()&&list.find("|"+ext+"|")!=list.npos;};
        if(is("|lnk|url|website|appref-ms|"))return C::Shortcut;
        if(is("|jpg|jpeg|jpe|png|webp|heic|heif|bmp|tiff|tif|avif|gif|ico|svg|psd|ai|eps|raw|dng|jfif|cr2|"))return C::Picture;
        if(is("|txt|pdf|doc|docx|docm|odt|wps|rtf|md|markdown|tex|epub|mobi|xps|ofd|"))return C::Document;
        if(is("|xls|xlsx|xlsm|xlsb|csv|tsv|ods|et|numbers|"))return C::Table;
        if(is("|ppt|pptx|pptm|pps|ppsx|dps|odp|key|"))return C::Slides;
        if(is("|mp4|webm|mov|avi|mkv|m4v|flv|wmv|mpg|mp3|wav|m4a|wma|ogg|flac|aac|opus|srt|ass|"))return C::Media;
        if(is("|js|jsx|ts|tsx|mjs|cjs|vue|html|htm|xml|css|scss|py|ipynb|java|kt|sql|json|jsonl|yaml|yml|php|go|rs|cs|c|cpp|h|hpp|sh|bat|cmd|ps1|vbs|toml|ini|lua|"))return C::Code;
        if(is("|zip|rar|7z|tar|gz|tgz|bz2|xz|zst|cab|iso|"))return C::Archive;
        if(is("|msi|msix|msixbundle|appx|appxbundle|exe|apk|deb|dmg|pkg|"))return C::Installer;
        return C::Other;
    }
    // Never open a shortcut, executable, or document to classify it.
    auto name=item.name;
    if(name.empty())name=item.path.substr(item.path.find_last_of("\\/")+1);
    for(auto& c:name)if(c>='A'&&c<='Z')c=static_cast<char>(c+32);
    const auto has=[&](std::initializer_list<const char*> words){
        for(auto word:words)if(name.find(word)!=name.npos)return true;
        return false;
    };
    if(has({"开发者工具","visual studio","vscode","vs code","visual code","ide(","developer","git bash","powershell","terminal","命令提示","终端","docker","python","sql","navicat","postman","jetbrains","pycharm","android studio","node.js","代码","开发模式","源码"}))return C::Developer;
    if(has({"图片工作台","电商图片","设计","插画","illustrator","after effects","photoshop","indesign","figma","sketch","blender","绘图","compositor","scribus","剪映","premiere","达芬奇","voicestudio","美图","剪辑","动画","图小二","制作","canva","画图","cad"}))return C::Design;
    if(has({"客服","电商","千牛","店铺","多店","拼多多","商家","网店","中台","推广","抖店","淘宝","天猫","京东","菜鸟","cainiao","订单","生意参谋","1688"}))return C::Shop;
    if(has({"chatgpt","claude","codex","gemini","deepseek","copilot","openclaw","clawchat","clawx","hermes agent","豆包","通义","千问","腾讯元宝","workbuddy","codebuddy","antigravity","opencode","qoder","kimi","ai工具","skills hub","cc switch","ollama","perplexity","cursor ide"})||name=="cursor")return C::Ai;
    if(has({"浏览器","microsoft edge","- edge","chrome","firefox","brave","opera browser","vivaldi","紫鸟","ego (lite)"})||name=="edge")return C::Browser;
    if(has({"证券","银行","u-bank","交易","股票","同花顺","东方财富","炒股","理财","基金","期货"}))return C::Finance;
    if(has({"微信支付","远程控制","todesk","向日葵","迅雷","网盘","vpn","加速","安全","桌面整理","winrar","7-zip","v2ray","lume","工具箱","powertoys","压缩","打印","everything","应用商店","控制面板"}))return C::Utilities;
    if(has({"微信","wechat","weixin","飞书","钉钉","腾讯会议","teams","discord","slack","skype","telegram","whatsapp","zoom","tim.exe","qq频道"})||name=="qq"||name=="tim")return C::Chat;
    if(has({"office","wps","word","excel","powerpoint","onenote","outlook","pdf","obsidian","notion","文档","笔记","记事本","日历","邮件","邮箱","表格","工作台","看板"}))return C::Office;
    if(has({"游戏","steam","epic games","wegame","扑克","战网","永劫","英雄联盟","模拟器","多开器","xbox","minecraft","原神","riot games"}))return C::Games;
    if(has({"音乐","酷狗","网易云","抖音","视频","哔哩","bilibili","播放器","vlc","spotify","potplayer","录音","小说","读书","影视","爱奇艺","优酷","快手"}))return C::Entertainment;
    return C::Other;
}
inline std::vector<Bucket> MakeCategories(const Collection& c,CategoryKey& active,
        std::vector<size_t>& matches,const ManualCategories* preferences=nullptr){
    using C=Category;
    if(c.desktopRole==DesktopRole::None){active=C::All;return {};}
    if(preferences&&preferences->role!=c.desktopRole)preferences=nullptr;
    std::array<size_t,static_cast<size_t>(C::Count)> counts{};
    std::map<std::string,size_t> custom;
    std::vector<CategoryKey> types;types.reserve(c.items.size());
    if(preferences)for(const auto& g:preferences->groups)custom.emplace(g.id,0);
    for(const auto& item:c.items){
        CategoryKey type=Categorize(c.desktopRole,item);
        if(preferences){
            const auto found=preferences->assigned.find(item.id);
            if(found!=preferences->assigned.end()&&preferences->Contains(found->second))type=found->second;
        }
        if(type.id.empty())++counts[static_cast<size_t>(type.kind)];
        else ++custom[type.id];
        types.push_back(std::move(type));
    }
    std::vector<Bucket> result{{C::All,c.items.size()}};
    for(size_t n=1;n<counts.size();++n){
        const auto type=static_cast<C>(n);
        // Keep destinations available after moving the last item out.
        if(counts[n]||CategoryDestination(c.desktopRole,type))result.push_back({type,counts[n]});
    }
    if(preferences)for(const auto& g:preferences->groups)
        result.push_back({CategoryKey::Custom(g.id),custom[g.id],g.name});
    if(std::none_of(result.begin(),result.end(),[&](const auto& b){return active==b.type;}))active=C::All;
    if(active!=C::All)matches.erase(std::remove_if(matches.begin(),matches.end(),[&](size_t n){
        return n>=types.size()||types[n]!=active;
    }),matches.end());
    return result;
}
}
