#pragma once
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>

namespace lume::shell {
struct DesktopRect {
    int x,y,w,h; // physical origin, logical (96 DPI) size, as in the widget stores
    bool operator==(const DesktopRect& r)const{return x==r.x&&y==r.y&&w==r.w&&h==r.h;}
};
struct DesktopLayoutTarget {
    std::function<DesktopRect()> read;
    std::function<bool(DesktopRect)> place;
};
struct DesktopSurface {
    int width=0,height=0,dpi=96;
    std::map<std::string,DesktopLayoutTarget> targets;
};
// Only reads the catalog on demand. No polling or per-frame work.
std::optional<std::wstring> DesktopLayoutReply(std::wstring_view raw,const std::string& glassPath,
                                               const std::function<DesktopSurface()>& surface);
} // namespace lume::shell
