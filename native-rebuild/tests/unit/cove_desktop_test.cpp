#include <objbase.h>
#include "platform/windows/dock/dock_menu_anchor.h"
#include "platform/windows/dock/dock_window.h"
#include "platform/windows/dynamic_island/media_timeline.h"
#include "platform/windows/material/capture_retry_policy.h"
#include "platform/windows/material/lens_clip.h"
#include "platform/windows/organizer/organizer_view.h"
#include "platform/windows/organizer/organizer_text.h"
#include "core/organizer/organizer_store.h"
#include <fstream>
#include <limits>
#include <numeric>
#include "platform/windows/dock/dock_target_repair.h"
#include "core/calendar/time_progress.h"
#include <filesystem>
#include <cmath>
#include "platform/windows/menu_bar/menu_bar_runtime.h"
#include "platform/windows/widget_ui/native_widget_window.h"
#include "platform/windows/widget_ui/idle_widget_frame.h"
#include "core/ui/page_bridge.h"
#include "core/ui/system_feature_page_commands.h"
#include "platform/windows/organizer/item_rename.h"
#include <iostream>
#include <utility>

using namespace lume;
using namespace lume::platform::windows;
namespace {
bool ok=true;
void Check(bool condition,const char* description) {
    if(!condition){std::cerr<<"FAIL: "<<description<<'\n';ok=false;}
}
void CheckOrganizer() {
    using namespace organizer;
    using C=Category;
    Collection group;
    group.desktopRole=DesktopRole::Files;
    group.items={{"1","C:\\sample.png","sample",ItemKind::Folder},
        {"2","C:\\file.JPG","sample A"},{"3","C:\\资料.docx","sample B"},
        {"4","C:\\file.XLSX","Book"},{"5","C:\\sample.Tar.Gz","archive"},
        {"6","C:\\sample.ps1","code"},{"7","C:\\a.PNG","sample C"},{"8","C:\\file","other"}};
    const auto originals=group.items;
    for (size_t i=0;i<group.items.size();++i)
        Check(Categorize(group.desktopRole,group.items[i])==std::array<C,8>{C::Folder,C::Picture,C::Document,C::Table,
            C::Archive,C::Code,C::Picture,C::Other}[i],"file classification");
    for(const auto& pair:std::vector<std::pair<std::string,C>>{{"微信",C::Chat},{"微信开发者工具",C::Developer},
        {"ChatGPT",C::Ai},{"Adobe Photoshop",C::Design},{"千牛",C::Shop},{"WPS Office",C::Office},
        {"Microsoft Edge",C::Browser},{"网易云音乐",C::Entertainment},{"Untitled",C::Other}}){
        const Item app{"x","C:\\test.lnk",pair.first,ItemKind::Shortcut};
        Check(Categorize(DesktopRole::Applications,app)==pair.second,"app classification");
    }
    OrganizerViewState v;
    v.visible=Search(group,"sample",OrganizerSearchKey);v.filtered=true;
    v.category=C::Picture;v.categories=MakeCategories(group,v.category,v.visible);
    Check(v.visible==std::vector<size_t>({1,6})&&v.categories.size()==12&&v.categories[0].count==8,
        "search intersects a category and preserves original indices");
    const auto layout=LayoutOrganizer(743,680,group,v);
    Check(layout.cells.size()==2&&layout.cells[1].index==6,"category view uses original items");
    Check(!layout.compactCategories&&layout.categories.size()==12&&layout.addCategory.width>0,"desktop-width categories");
    for(size_t i=0;i<layout.categories.size();++i){
        const auto r=layout.categories[i];
        const auto hit=HitOrganizer(743,680,group,r.x+r.width/2,r.y+r.height/2,v);
        Check(hit.kind==OrganizerHit::Kind::Category&&hit.index==i&&r.y+r.height<layout.viewport.y&&
            r.x+r.width<=743,"category click, bounded above the files");
    }
    v.searchOpen=true;
    const auto narrowLayout=LayoutOrganizer(230,315,group,v);
    Check(narrowLayout.compactCategories&&narrowLayout.categories.size()==1&&narrowLayout.categories.front().y>narrowLayout.searchInput.y+narrowLayout.searchInput.height,
        "narrow panel shows dropdown, independent of search field");
    group.mode=Mode::Collapsed;
    Check(LayoutOrganizer(260,44,group,v).categories.empty(),"no overlay on collapsed tabs");
    v.category=C::All;v.visible=Search(group,"",OrganizerSearchKey);MakeCategories(group,v.category,v.visible);
    Check(v.visible.size()==originals.size(),"all restores every item");
    for(size_t i=0;i<originals.size();++i)Check(group.items[i].path==originals[i].path,"filter must not reorder files");
    group.items.erase(group.items.begin()+6);group.items.erase(group.items.begin()+1);
    v.category=C::Picture;v.visible=Search(group,"",OrganizerSearchKey);MakeCategories(group,v.category,v.visible);
    Check(v.category==C::Picture&&v.visible.empty(),"empty file destination remains selectable");
    group.desktopRole=DesktopRole::None;
    Check(MakeCategories(group,v.category,v.visible).empty(),"manual collections untouched");
}
void CheckTransportAndPlacement(){
    const auto rate=ReadMediaTimeline(120,10,4,true,true,1.5);
    Check(rate.known&&rate.position==16,"playback rate applied");
    Check(!ReadMediaTimeline(120,10,4,false,true).known,"do not synthesize a timeline");
    Check(MediaSeekTicks(100,500000100,100,500000100,1.25)==12500100,"seek relative to timeline start");
    Check(MediaSeekTicks(0,500000100,100,19000000,15)==19000000,"seek within allowed window");
    Check(!MediaSeekTicks(0,500000100,0,0,1)&&!MediaSeekTicks(0,300,1,300,std::numeric_limits<double>::quiet_NaN()),
        "invalid or unavailable seek targets blocked");
    const RECT work{-1920,0,0,1080};
    for(auto edge:{dock::Edge::Top,dock::Edge::Left,dock::Edge::Bottom,dock::Edge::Right}){
        const auto menu=PlaceDockMenu({nullptr,{-1000,470,-920,550},edge},{-960,510},work,312,260,-6,12);
        RECT intersection{};
        const RECT bar{-1000,470,-920,550};
        Check(!IntersectRect(&intersection,&menu.bounds,&bar)&&menu.bounds.left>=work.left&&
            menu.bounds.right<=work.right&&menu.bounds.top>=work.top&&menu.bounds.bottom<=work.bottom,"menu clears all dock edges");
    }
    const RECT region{-200,0,65,300},secondary{-1920,0,0,1080},primary{0,0,3840,2160};
    const auto clipped=lume_glass::CaptureRegion(region,{secondary});
    auto shadow=lume_glass::LensScissor(region,primary,0,0,-130.f,100.f,128.f,48.f,34);
    Check(clipped.right==0&&IsRectEmpty(&shadow),"capture padding does not open another monitor");
    shadow=lume_glass::LensScissor(region,primary,0,0,-127.f,100.f,128.f,48.f,34);
    Check(shadow.left==0&&shadow.right>0,"actual body crossing draws on both monitors");
    capture_retry::CaptureRetryPolicy retries;
    const capture_retry::CaptureRetryIdentity key{12,21,30};
    Check(retries.RecordFailure(key,0)==1000 && retries.RecordFailure(key,1000)==3000 &&
        !retries.IsCoolingDown({12,22,30},1500),"retry limited to window, process and device");
    retries.RecordSuccess(key);Check(!retries.IsCoolingDown(key,1500),"recovered capture clears cooldown");
}
// Optional read-only render probe. Only counts and standard labels are drawn,
// with empty item data and no icon loader or file system enumeration.
bool RenderCategories() {
    std::ifstream file("organizer-preferences.json",std::ios::binary);
    std::string contents{std::istreambuf_iterator<char>(file),{}};
    organizer::State state;
    if(!organizer::Decode(contents,state,OrganizerPathKey))return false;
    unsigned rendered=0;
    for(const auto& group:state.collections){
        if(group.desktopRole==organizer::DesktopRole::None)continue;
        const bool apps=group.desktopRole==organizer::DesktopRole::Applications;
        OrganizerViewState v;
        v.tabs={L"桌面",L"文件",L"新增"};v.activeTab=apps?0:1;
        v.category=apps?organizer::Category::Ai:organizer::Category::Folder;
        v.categories=organizer::MakeCategories(group,v.category,v.visible);
        size_t total=0;
        for(auto b:v.categories){
            std::cout<<OrganizerUtf8(CategoryLabel(b))<<" "<<b.count<<"  ";
            if(b.type!=organizer::Category::All) total+=b.count;
        }
        std::cout<<std::endl;
        if(v.categories.empty() || total!=group.items.size())return false;
        organizer::Collection blank;blank.desktopRole=group.desktopRole;
        const auto layout=LayoutOrganizer(743,680,blank,v);
        if(layout.categories.empty())return false;
        const auto height=layout.viewport.y;
        WidgetCanvas canvas;
        if(!canvas.Begin(743,height,144))return false;
        canvas.Rounded({0,0,743,height},17,0x283649,1.f);
        DrawOrganizer(canvas,743,680,blank,{},{},v);
        WidgetBitmap image;
        if(!canvas.Finish(image))return false;
        BITMAPFILEHEADER h{};BITMAPINFOHEADER info{};
        info.biSize=sizeof(info);info.biWidth=static_cast<LONG>(image.width);info.biHeight=-static_cast<LONG>(image.height);
        info.biPlanes=1;info.biBitCount=32;info.biSizeImage=static_cast<DWORD>(image.pixels.size()*4);
        h.bfType=0x4d42;h.bfOffBits=sizeof(h)+sizeof(info);h.bfSize=h.bfOffBits+info.biSizeImage;
        std::ofstream out(apps?"apps.bmp":"files.bmp",std::ios::binary);
        out.write(reinterpret_cast<const char*>(&h),sizeof(h));out.write(reinterpret_cast<const char*>(&info),sizeof(info));
        out.write(reinterpret_cast<const char*>(image.pixels.data()),info.biSizeImage);
        if(!out)return false;
        ++rendered;
    }
    return rendered==2;
}
void CheckUpgrade() {
    namespace fs=std::filesystem;
    wchar_t path[32768]{};
    if(!GetModuleFileNameW(nullptr,path,32768)){Check(false,"fixture path");return;}
    const auto root=fs::path(path).parent_path()/L"verification"/(L"CoveUpgrade-"+std::to_wstring(GetCurrentProcessId())+L"-"+std::to_wstring(GetTickCount64()));
    const auto old=root/L"app-1.7"/L"SampleLocal.exe",next=root/L"app-1.8"/L"SampleLocal.exe";
    fs::create_directories(next.parent_path());
    fs::copy_file(path,next);
    Check(dock_sources::RepairDockTarget(old.u8string())==next.u8string(),"resolve upgraded executable");
    Check(dock_sources::RepairDockTarget(next.u8string())==next.u8string(),"intact pins remain intact");
    Check(!fs::exists(old),"missing file is never recreated");
    dock_sources::DockShortcutCache cache([]{return std::vector<dock_sources::DockShortcutCache::RegisteredApp>{};});
    const auto link=(root/L"SampleLocal.lnk").u8string();
    cache.Refresh({link});
    Check(cache.LaunchPath(link).empty(),"no guessed shortcut identities");
    const auto duplicate=root/L"app-1.8.0"/L"SampleLocal.exe";
    fs::create_directories(duplicate.parent_path());
    fs::copy_file(path,duplicate);
    Check(dock_sources::RepairDockTarget(old.u8string())==old.u8string(),"ambiguous upgrades are skipped");
    for(const auto& entry:{next,duplicate}){fs::remove(entry);fs::remove(entry.parent_path());}
    fs::remove(root);
    const auto full=ui::TaskbarPreferencesForPage(ui::ParsePageCommand(L"v1|taskbar|full|true"),{});
    Check(full&&full->enabled&&!full->transparentTaskbar&&taskbar::WantsFullHiding(*full,false),"one-step taskbar hiding");
    if(full){
        const auto off=ui::TaskbarPreferencesForPage(ui::ParsePageCommand(L"v1|taskbar|full|false"),*full);
        Check(off&&!off->enabled&&!off->autoHideTaskbar,"restore Windows without enabling transparency");
    }
    Check(!ValidRenameLeaf(L"CON.txt")&&!ValidRenameLeaf(L"..")&&!ValidRenameLeaf(L"a/b"),"reserved or non-leaf names");
    Check(ItemRenameTarget(L"C:\\temp\\a.lnk",L"b",true)==L"C:\\temp\\b.lnk","retain shortcut extension");
    const auto progress=calendar::TimeProgress({2028,2,29},43200);
    Check(progress[0]==.5&&std::abs(progress[1]-28.5/29)<1e-10&&std::abs(progress[2]-59.5/366)<1e-10,"leap-day progress");
}
void CheckMenu() {
    menu_bar::Preferences p,decoded;
    p.material=menu_bar::Material::Liquid;
    p.applicationMenus=false;
    Check(menu_bar::Decode(menu_bar::Encode(p),decoded)&&decoded==p,"bar preferences");
    Check(!menu_bar::Decode("{\"version\":999}",decoded),"unknown version");
    Check(ui::ParsePageCommand(L"v1|dock|topBar|false")==ui::PageCommand::TopBarOff,"typed toggle");
    Check(ui::ParsePageCommand(L"v1|dock|topBarMaterial|automatic")==ui::PageCommand::TopBarAutomatic,"typed material");
    Check(ui::ParsePageCommand(L"v1|organizer|darkLabels|true")==ui::PageCommand::OrganizerDarkLabelsOn,"dark labels");
    MenuBarRuntime bar;
    MenuBarRuntime::Options options;
    options.systemEffects=false;
    options.instance=GetModuleHandleW(nullptr);
    if(!bar.Initialize(std::move(options),p)){Check(false,bar.Error().c_str());return;}
    const auto stats=bar.Inspect();
    Check(bar.Running()&&stats.bars>=1&&stats.registeredAppBars==0,"isolated menu windows");
    for(auto window:bar.Handles())
        Check(IsWindow(window)&&!bar.StatusItems(window).empty(),"rendered status items");
    // Let both native surfaces pass the idle threshold on the private
    // desktop. Snapshots must still work when the source DIB has retired.
    {
        DockWindow dockWindow(GetModuleHandleW(nullptr),{});
        DockAppearance appearance;
        appearance.transparent=true;
        const std::vector<dock::Item> entries{{dock::Kind::Launchpad,{},"Launchpad",false},
            {dock::Kind::Lume,{},"Lume",true,0},{dock::Kind::Pinned,"C:/Apps/a.exe","A",false,0}};
        Check(dockWindow.Show(entries,appearance),"private dock for idle capture");
        const auto pump=[](ULONGLONG ms){
            const auto deadline=GetTickCount64()+ms;
            while(GetTickCount64()<deadline){
                MSG msg{};
                while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
                    TranslateMessage(&msg);DispatchMessageW(&msg);
                }
                Sleep(10);
            }
        };
        pump(700);
        const auto original=dockWindow.IconLayerBitmap();
        pump(5100);
        const auto idle=dockWindow.IconLayerBitmap();
        Check(!original.pixels.empty()&&original.width==idle.width&&original.height==idle.height&&
              original.pixels==idle.pixels,"Dock BGRA pixels identical after idle and restore");
        for(auto window:bar.Handles()){
            WidgetBitmap current;
            Check(bar.CaptureFrame(window,current)&&!current.pixels.empty(),"menu snapshot after idle");
        }
        bar.Refresh();
        for(auto window:bar.Handles()){
            WidgetBitmap current;
            Check(bar.CaptureFrame(window,current)&&!current.pixels.empty(),"menu redraw after idle");
        }
    }
    p.allDisplays=false;
    p.applicationMenus=true;
    Check(bar.Apply(p)&&bar.Handles().size()==1,"primary only");
    for(auto m:{menu_bar::Material::Frosted,menu_bar::Material::Automatic,menu_bar::Material::Transparent}) {
        p.material=m;
        Check(bar.Apply(p)&&bar.Running(),"switch material");
    }
    p.enabled=false;
    Check(bar.Apply(p)&&!bar.Running()&&bar.Handles().empty(),"turn off");
    p.enabled=true;
    Check(bar.Apply(p)&&bar.Running(),"turn on");
    bar.Shutdown();
    const auto after=bar.Inspect();
    Check(!after.bars&&!after.foregroundHooks&&!after.objectHooks&&!after.statusTimer,"release hooks and windows");
}
void CheckIdleFrame() {
    IdleWidgetFrame cache;
    LayeredSurface frame;
    WidgetCanvas canvas;
    if(!canvas.Begin(808,680,144)){Check(false,"start idle frame");return;}
    canvas.Rounded({.5f,.5f,807,679},17,0x282346,.36f);
    canvas.Text(L"泊岸 · Desktop",{20,20,220,40},16);
    canvas.Rounded({30,80,32,32},7,0x02a7ff,.83f);
    if(!canvas.Finish(frame)){Check(false,"paint idle frame");return;}
    const auto w=frame.Width(),h=frame.Height();
    const std::vector<UINT32> pixels(frame.Pixels(),frame.Pixels()+w*h);
    for(int i=0;i<3;++i){
        Check(cache.Pack(frame)&&cache.Packed()&&!frame.Pixels(),"release idle DIB");
        Check(cache.Restore(frame)&&!cache.Packed()&&w==frame.Width()&&h==frame.Height()&&
            std::equal(pixels.begin(),pixels.end(),frame.Pixels()),"exact idle BGRA round trip");
    }
    Check(cache.Pack(frame),"pack before redraw");
    cache.Reset();
    Check(!cache.Restore(frame),"discard old pixels on redraw");
    Check(frame.EnsureSize(32,32)&&!cache.Pack(frame)&&frame.Pixels(),"retain small DIB");
    if(!frame.EnsureSize(512,512)){Check(false,"allocate noisy frame");return;}
    UINT32 state=12345;
    for(unsigned i=0;i<512*512;++i){
        state^=state<<13;state^=state>>17;state^=state<<5;
        frame.Pixels()[i]=state;
    }
    Check(!cache.Pack(frame)&&frame.Pixels()&&frame.Pixels()[512*512-1]==state,"retain incompressible pixels");
}
std::vector<UINT32> PrintWidget(HWND handle) {
    RECT rect{};
    LayeredSurface copy;
    if(!GetClientRect(handle,&rect)||!copy.EnsureSize(rect.right,rect.bottom))return {};
    SendMessageW(handle,WM_PRINTCLIENT,reinterpret_cast<WPARAM>(copy.Dc()),PRF_CLIENT);
    GdiFlush();
    return {copy.Pixels(),copy.Pixels()+copy.Width()*copy.Height()};
}
void CheckWidget() {
    widget::Limits limits{};
    auto p=widget::Defaults(limits);
    p.enabled=p.transparent=true;
    WidgetWindowPorts ports;
    int saves=0;
    widget::Preferences saved;
    ports.draw=[](WidgetCanvas& c,float,float){c.Text(L"Test",{20,20,140,20},12);};
    ports.action=[&](WidgetAction a,const widget::Preferences& next){
        if(a==WidgetAction::Bounds){saved=next;++saves;}
    };
    NativeWidgetWindow widget(GetModuleHandleW(nullptr),L"Test",limits,std::move(ports));
    if(!widget.Configure(p)||!widget.Start()){Check(false,"start widget");return;}
    const auto handle=widget.Handle();
    const auto initial=PrintWidget(handle);
    const auto end=GetTickCount64()+4300;
    while(GetTickCount64()<end){
        MSG msg{};
        while(PeekMessageW(&msg,handle,0,0,PM_REMOVE))DispatchMessageW(&msg);
        Sleep(15);
    }
    Check(std::any_of(initial.begin(),initial.end(),[](UINT32 pixel){return pixel!=0;})&&
          PrintWidget(handle)==initial,"WM_PRINTCLIENT after drawing resources go idle");
    SendMessageW(handle,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),0);
    SendMessageW(handle,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,WHEEL_DELTA/2),0);
    Check(saves==0,"normal and fractional wheel");
    SendMessageW(handle,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,WHEEL_DELTA/2),0);
    Check(saves==1&&saved.width>p.width&&saved.height>p.height,"proportional zoom");
    p.locked=true;
    Check(widget.Configure(p),"lock widget");
    SendMessageW(handle,WM_MOUSEWHEEL,MAKEWPARAM(MK_CONTROL,WHEEL_DELTA),0);
    Check(saves==1,"locked size");
    widget.Stop();

    WidgetWindowPorts split;
    split.draw=[](WidgetCanvas& c,float,float){c.Text(L"Split",{24,30,130,32},17);};
    split.hitShape=[](float w,float h){return std::vector<WidgetRect>{{0,h-12,w,12}};};
    NativeWidgetWindow spectrum(GetModuleHandleW(nullptr),L"SplitTest",limits,std::move(split));
    p.width=710;p.height=630;
    if(!spectrum.Configure(p)||!spectrum.Start()){Check(false,"start split widget");return;}
    const auto owner=spectrum.Handle();
    const auto beforeIdle=PrintWidget(owner);
    const auto timeout=GetTickCount64()+4350;
    while(GetTickCount64()<timeout){
        MSG msg{};
        while(PeekMessageW(&msg,owner,0,0,PM_REMOVE))DispatchMessageW(&msg);
        Sleep(15);
    }
    ShowWindow(owner,SW_HIDE);
    ShowWindow(owner,SW_SHOWNOACTIVATE);
    Check(std::any_of(beforeIdle.begin(),beforeIdle.end(),[](UINT32 px){return (px>>24)>4;})&&
          beforeIdle==PrintWidget(owner),"idle split widget prints the display, not its hit mask");
    spectrum.Stop();
}
}
int main(int argc,char** argv) {
    auto original=GetThreadDesktop(GetCurrentThreadId());
    auto name=L"CoveTest-"+std::to_wstring(GetCurrentProcessId());
    auto desktop=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
    if(!desktop||!SetThreadDesktop(desktop))return 1;
    const auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(argc==2&&std::string(argv[1])=="--render-categories"){
        Check(RenderCategories(),"read-only category preview");
    }else{
    CheckOrganizer();
    CheckTransportAndPlacement();
    CheckUpgrade();
    CheckMenu();
    CheckIdleFrame();
    CheckWidget();
    }
    if(SUCCEEDED(com))CoUninitialize();
    if(SetThreadDesktop(original))CloseDesktop(desktop);
    return ok?0:1;
}
