#include "apps/shell/token_garden.h"
#include "core/widget/widget_preferences_store.h"
#include "platform/windows/local_settings_file_store.h"
#include "platform/windows/widget_ui/native_widget_window.h"
#include "vendor/nlohmann/json.hpp"
#include <filesystem>
#include <shlobj.h>
#include <windowsx.h>

namespace lume::shell {
namespace {
using namespace platform::windows;
namespace fs=std::filesystem;
using Json=nlohmann::json;
constexpr UINT_PTR RefreshId=0x78b0,PollId=0x78b1;
constexpr widget::Limits GardenLimits{600,192,450,152,900,350};
int Today(){
    SYSTEMTIME t{}; GetLocalTime(&t);
    return t.wYear*10000+t.wMonth*100+t.wDay;
}
const char* const Tools[]={"codex","claude","openCode","workBuddy","hermes","deepSeek","gemini"};
}
struct TokenGarden::Impl {
    fs::path root;
    LocalSettingsFileStore files;
    widget::PreferencesStore store{files,GardenLimits};
    widget::Preferences prefs=widget::Defaults(GardenLimits);
    GardenStats stats;
    std::function<void()> notify;
    HANDLE process=nullptr;
    ULONGLONG launched=0;
    bool details=false;
    float width=600,height=192;
    NativeWidgetWindow window;
    Impl(HINSTANCE instance,const std::string& path,bool test):
        root(test||path.empty()?fs::path{}:fs::u8path(path).parent_path()),
        window(instance,L"泊岸 · Token 花园",GardenLimits,Ports()){}
    ~Impl(){Stop();}
    std::string Settings() const{return (root/L"token-garden.json").u8string();}
    fs::path Snapshot() const{return root/L"token-garden-today.json";}
    void Release(){
        if(process){CloseHandle(process);process=nullptr;}
    }
    void Stop(){
        if(const auto hwnd=window.Handle()){KillTimer(hwnd,PollId);KillTimer(hwnd,RefreshId);}
        Release();
        window.Stop();
    }
    bool Read(){
        std::string bytes;
        if(!files.ReadBounded(Snapshot().u8string(),2048,bytes))return false;
        const auto doc=Json::parse(bytes,nullptr,false);
        if(!doc.is_object()||!doc.contains("version")||doc["version"]!=1||!doc.contains("date")||doc["date"]!=Today())return false;
        GardenStats next;
        next.date=Today();
        for(size_t i=0;i<next.values.size();++i){
            auto it=doc.find(Tools[i]);
            if(it==doc.end()||!it->is_number_integer()||*it< -2||*it>9007199254740991LL)return false;
            next.values[i]=it->get<long long>();
        }
        stats=next;
        return true;
    }
    void Finish(bool ok){
        KillTimer(window.Handle(),PollId);Release();
        if(!ok||!Read())stats.stale=true;
        if(stats.date!=Today()){stats.date=0;stats.values.fill(0);}
        window.Paint();
    }
    void Collect(){
        if(process||!window.Handle()||root.empty())return;
        // Use the installed system Node runtime in a short-lived, hidden process.
        // Only the bundled local collector runs, without a server or a shell.
        PWSTR base=nullptr;
        if(FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFiles,0,nullptr,&base))){Finish(false);return;}
        const auto node=fs::path(base)/L"nodejs"/L"node.exe";
        CoTaskMemFree(base);
        wchar_t exe[32768]{};
        if(!GetModuleFileNameW(nullptr,exe,32768)){Finish(false);return;}
        const auto script=fs::path(exe).parent_path()/L"garden"/L"today.mjs";
        std::wstring args=L"\""+node.wstring()+L"\" --no-warnings --no-addons \""+script.wstring()+L"\" \""+Snapshot().wstring()+L"\"";
        STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESHOWWINDOW;si.wShowWindow=SW_HIDE;
        PROCESS_INFORMATION pi{};
        if(!CreateProcessW(node.c_str(),args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS,
                           nullptr,root.c_str(),&si,&pi)){Finish(false);return;}
        CloseHandle(pi.hThread);process=pi.hProcess;launched=GetTickCount64();
        SetTimer(window.Handle(),PollId,250,nullptr);
    }
    bool Start(){
        if(!prefs.enabled){Stop();return true;}
        if(!window.Configure(prefs))return false;
        if(window.Handle())return true;
        if(Read())stats.stale=true;
        if(!window.Start())return false;
        prefs=window.PreferredBounds();
        SetTimer(window.Handle(),RefreshId,45000,nullptr);
        Collect();return true;
    }
    bool Apply(widget::Preferences next){
        const auto prior=prefs;
        prefs=next;
        if(!Start()||!store.Save(Settings(),prefs)){
            prefs=prior;Start();return false;
        }
        return true;
    }
    WidgetWindowPorts Ports(){
        WidgetWindowPorts p;
        p.glass=false;p.hoverPane=false;p.canRefresh=true;p.supportsNoMaterial=false;
        p.draw=[this](auto& c,float w,float h){width=w;height=h;DrawGarden(c,w,h,stats,details);};
        p.action=[this](WidgetAction action,const widget::Preferences& rect){
            if(action==WidgetAction::Refresh){Collect();return;}
            if(action==WidgetAction::Settings){details=!details;window.Paint();return;}
            auto next=prefs;
            if(action==WidgetAction::Close)next.enabled=false;
            else if(action==WidgetAction::Lock)next.locked=!next.locked;
            else if(action==WidgetAction::Bounds)next=rect;
            else if(action==WidgetAction::Reset){next.width=600;next.height=192;next.locked=false;}
            else return;
            if(Apply(next)&&action==WidgetAction::Close&&notify)notify();
        };
        p.interactiveAt=[this](float x,float y){return x>width*.026f&&x<width*.32f&&y>height*.69f&&y<height*.95f;};
        p.event=[this](HWND hwnd,UINT msg,WPARAM wp,LPARAM lp)->std::optional<LRESULT>{
            if(msg==WM_LBUTTONDOWN){
                POINT cursor{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
                const float k=96.f/static_cast<float>(GetDpiForWindow(hwnd));
                if(static_cast<float>(cursor.x)*k>width*.026f&&static_cast<float>(cursor.x)*k<width*.32f&&static_cast<float>(cursor.y)*k>height*.69f&&static_cast<float>(cursor.y)*k<height*.95f){
                    details=!details;window.Paint();return 0;
                }
            }
            if(msg==WM_TIMER&&wp==RefreshId){
                if(window.ContentVisible()||Today()!=stats.date)Collect();
                return 0;
            }
            if(msg==WM_TIMER&&wp==PollId&&process){
                DWORD exitCode=0;
                if(WaitForSingleObject(process,0)==WAIT_OBJECT_0)Finish(GetExitCodeProcess(process,&exitCode)&&exitCode==0);
                else if(GetTickCount64()-launched>30000)Finish(false);
                return 0;
            }
            return {};
        };
        return p;
    }
};
TokenGarden::TokenGarden(HINSTANCE h,const std::string& s,bool t):impl_(std::make_unique<Impl>(h,s,t)){}
TokenGarden::~TokenGarden()=default;
bool TokenGarden::Restore(){
    if(impl_->root.empty())return true;
    impl_->prefs=impl_->store.Load(impl_->Settings()).value;
    return impl_->Start();
}
void TokenGarden::OnChanged(std::function<void()> fn){impl_->notify=std::move(fn);}
HWND TokenGarden::Handle()const{return impl_->window.Handle();}
void TokenGarden::Shutdown(){impl_->Stop();}
std::wstring TokenGarden::State()const{
    return Handle()?LR"({"version":1,"type":"garden-state","enabled":true})":
        LR"({"version":1,"type":"garden-state","enabled":false})";
}
std::optional<std::wstring> TokenGarden::Command(std::wstring_view raw){
    if(raw.size()>200||raw.find(L"garden")==std::wstring_view::npos)return {};
    const auto m=Json::parse(raw,nullptr,false);
    if(!m.is_object()||m.size()!=4||!m.contains("scope")||m["scope"]!="glass-settings"||
        !m.contains("version")||m["version"]!=1||!m.contains("action")||m["action"]!="garden"||
        !m.contains("value")||!m["value"].is_boolean())return {};
    if(!impl_->root.empty()){
        auto next=impl_->prefs;next.enabled=m["value"].get<bool>();
        impl_->Apply(next);
    }
    return State();
}
} // namespace lume::shell
