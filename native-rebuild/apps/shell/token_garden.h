#pragma once
#include "platform/windows/widget_ui/widget_canvas.h"
#include <windows.h>
#include <array>
#include <memory>
#include <functional>
#include <optional>
#include <string_view>

namespace lume::shell {
struct GardenStats {
    std::array<long long,7> values{};
    int date=0;
    bool stale=false;
};
void DrawGarden(platform::windows::WidgetCanvas&,float,float,const GardenStats&,bool details);
class TokenGarden final {
public:
    TokenGarden(HINSTANCE,const std::string& settings,bool verification);
    ~TokenGarden();
    bool Restore();
    void Shutdown();
    HWND Handle() const;
    std::wstring State() const;
    std::optional<std::wstring> Command(std::wstring_view);
    void OnChanged(std::function<void()>);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
