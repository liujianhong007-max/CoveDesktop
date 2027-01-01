#pragma once
#include <windows.h>
#include <functional>
#include <memory>
#include <string>
#include <vector>
namespace lume::platform::windows {
enum class Pane { Home, Wallpaper, Widgets, Layouts, Organizer, Dock, Menu, Island, Taskbar, Icons, Settings, Tasks, Pointer };
struct ControlRow {
    enum Kind { Group, Action, Switch, Picture, Plan, Hero, Info, Choices, Days };
    using Run=std::function<void()>;
    Kind kind=Action;
    std::wstring title, note;
    Run run, detail;
    bool on=false,included=false;
    std::wstring art;
    struct Option {std::wstring text; Run run; bool selected=false;};
    std::vector<Option> choices;
    std::function<void(size_t,size_t)> reorder;
    std::vector<RECT> blocks;
    ControlRow(Kind k,std::wstring name,std::wstring hint={}, Run invoke={},bool active=false, Run extra={})
        :kind(k),title(std::move(name)),note(std::move(hint)),run(std::move(invoke)),detail(std::move(extra)),on(active){}
};
struct NativeScreen {
    std::vector<ControlRow> rows;
    ControlRow::Run advanced;
    std::wstring advancedName=L"更多设置";
};
class CoveManager final {
    struct View;
    std::unique_ptr<View> view_;
public:
    using Builder=std::function<NativeScreen(Pane)>;
    CoveManager();
    ~CoveManager();
    bool Show(HINSTANCE instance,Pane page,Builder build);
    void Select(Pane page);
    void Close();
    void Refresh();
    HWND Handle() const;
    Pane Current() const;
};
}
