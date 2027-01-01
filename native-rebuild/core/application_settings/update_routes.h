#pragma once
#include "core/application_settings/application_settings.h"
#include <string>
#include <string_view>

namespace lume::application_settings::routes {
inline constexpr std::string_view CNB="https://cnb.cool/menghuangongdian/Covedesktop/-/releases/download/v";
inline constexpr std::string_view GitHub="https://github.com/liujianhong007-max/CoveDesktop/releases/download/v";
inline constexpr wchar_t CnbFeed[]=L"/menghuangongdian/Covedesktop/-/git/raw/main/updates.json";
inline constexpr wchar_t GithubFeed[]=L"/liujianhong007-max/CoveDesktop/main/updates.json";

inline std::string Asset(const std::string& version, bool domestic) {
    return std::string(domestic ? CNB : GitHub)+version+"/CoveDesktop-"+version+"-x64-Full-Setup.exe";
}

inline std::string DeltaAsset(const std::string& version,const std::string& from,bool domestic) {
    return std::string(domestic ? CNB : GitHub)+version+"/CoveDesktop-"+from+"-to-"+version+"-x64-Delta.exe";
}

// An attempt owns its request, file handle and hash. Discard all three before retrying.
template<class Attempt>
auto TryBoth(const Cancellation& cancel, Attempt attempt) -> decltype(attempt(true)) {
    if (cancel.cancelled) return {{}, "update-cancelled"};
    auto result=attempt(true);
    if (cancel.cancelled) return {{}, "update-cancelled"};
    if (result.error.empty() || result.error=="update-cancelled" || result.error=="update-cache")
        return result;
    return attempt(false);
}
}
