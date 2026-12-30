#pragma once
#include "platform/windows/dynamic_island/island_tools_data.h"

namespace lume::platform::windows {
class ClipDrawer {
    struct Impl;
    std::unique_ptr<Impl> impl;
public:
    ClipDrawer();
    ~ClipDrawer();
    bool Start(HINSTANCE,std::shared_ptr<IslandToolsData>,bool registerShortcut=true);
    HWND Handle() const;
    void Toggle();
    void Refresh();
    void Stop();
};
}
