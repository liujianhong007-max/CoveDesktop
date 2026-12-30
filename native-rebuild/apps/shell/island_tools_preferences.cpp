#include "apps/shell/island_tools_preferences.h"
#include "vendor/nlohmann/json.hpp"

namespace lume::shell {
namespace {
using Json = nlohmann::json;
constexpr std::size_t MaxFileBytes = 1024;
Json Encode(const IslandToolsSettings& value) {
    return {{"clipboardEnabled", value.clipboardEnabled}, {"stashEnabled", value.stashEnabled},
        {"clipboardLimit", value.clipboardLimit},{"order",static_cast<int>(value.policy.order)},
        {"days",value.policy.days},{"clearOnExit",value.policy.clearOnExit},
        {"text",value.policy.text},{"links",value.policy.links},{"images",value.policy.images},{"files",value.policy.files}};
}
bool Decode(const Json& value, IslandToolsSettings& out) {
    if (!value.is_object() || (value.size()!=3 && value.size()!=10) || !value.contains("clipboardEnabled") ||
        !value["clipboardEnabled"].is_boolean() || !value.contains("stashEnabled") ||
        !value["stashEnabled"].is_boolean() || !value.contains("clipboardLimit") ||
        !value["clipboardLimit"].is_number_integer() || value["clipboardLimit"] < 1 ||
        value["clipboardLimit"] > 1000) return false;
    out = {value["clipboardEnabled"].get<bool>(), value["stashEnabled"].get<bool>(),
        value["clipboardLimit"].get<int>()};
    if(value.size()==3)return true;
    for(const auto* key:{"text","links","images","files","clearOnExit"})
        if(!value.contains(key)||!value[key].is_boolean())return false;
    if(!value.contains("order")||!value["order"].is_number_integer()||value["order"]<0||value["order"]>2||
       !value.contains("days")||!value["days"].is_number_integer()||value["days"]<0||value["days"]>30)return false;
    auto& p=out.policy;
    p.order=static_cast<dynamic_island::ClipboardPolicy::Order>(value["order"].get<int>());
    p.days=value["days"].get<int>();p.clearOnExit=value["clearOnExit"].get<bool>();
    p.text=value["text"].get<bool>();p.links=value["links"].get<bool>();
    p.images=value["images"].get<bool>();p.files=value["files"].get<bool>();
    return p.Valid();
}
}
IslandToolsPreferences::IslandToolsPreferences(settings::IFileStore& files, const std::string& islandPath)
    : files_(files), path_(islandPath.empty() ? std::string{} : islandPath + ".tools-settings") { Load(); }
void IslandToolsPreferences::Load() {
    if (path_.empty() || !files_.Exists(path_)) return;
    std::string data;
    if (files_.ReadBounded(path_, MaxFileBytes, data)) {
        const auto value = Json::parse(data, nullptr, false);
        if (value.is_object() && value.size() == 2 && value.contains("version") &&
            value["version"].is_number_integer() && value["version"] == 1 && value.contains("preferences") &&
            [&]{IslandToolsSettings loaded;
                if(!Decode(value["preferences"],loaded))return false;
                preferences_=loaded;return true;}()) return;
    }
    error_ = "load";
}
bool IslandToolsPreferences::Commit(const IslandToolsSettings& next) {
    if (!next.policy.Valid() || next.clipboardLimit < 1 || next.clipboardLimit > 1000) { error_ = "invalid"; return false; }
    if (path_.empty()) { error_ = "save"; return false; }
    const auto temporary = path_ + ".tmp";
    const auto data = Json{{"version", 1}, {"preferences", Encode(next)}}.dump();
    if (files_.Write(temporary, data) && files_.Rename(temporary, path_)) {
        preferences_ = next; error_.clear(); return true;
    }
    files_.Remove(temporary); error_ = "save"; return false;
}
}
