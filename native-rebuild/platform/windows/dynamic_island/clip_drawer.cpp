#include "platform/windows/dynamic_island/clip_drawer.h"
#include "platform/windows/dynamic_island/clipboard_privacy.h"
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#include <ole2.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <chrono>
#include <map>
#include "platform/windows/widget_ui/layered_surface.h"
#include <cwctype>

namespace lume::platform::windows {
namespace {
using Rect=Gdiplus::RectF;
using Color=Gdiplus::Color;
using Clip=std::shared_ptr<const IslandClip>;
constexpr UINT RefreshMessage=WM_APP+352;
constexpr int CloseBtn=1,Previous=2,Next=3,Add=4,GroupLeft=5,GroupRight=6,Copy=7,Favorite=8,Preview=9;
constexpr int Filter=10,Group=20,Card=100,Star=200;
constexpr DWORD Ink=0xff17253c,Muted=0xff566782,Blue=0xff0878ec,White=0xffffffff;
constexpr const wchar_t* Types[]={L"全部",L"文字",L"图片",L"文件",L"链接",L"收藏"};
int Category(const IslandClip& item){
    if(item.kind==IslandClip::Kind::Image)return 2;
    if(item.kind==IslandClip::Kind::Files)return 3;
    auto start=item.text.find_first_not_of(L" \t\r\n");
    if(start!=item.text.npos&&(!_wcsnicmp(item.text.c_str()+start,L"https://",8)||!_wcsnicmp(item.text.c_str()+start,L"http://",7)))return 4;
    return 1;
}
bool Contains(const std::wstring& s,const std::wstring& q){
    return q.empty()||(!s.empty()&&FindStringOrdinal(FIND_FROMSTART,s.c_str(),-1,q.c_str(),-1,TRUE)>=0);
}
std::wstring Age(std::uint64_t t){
    FILETIME ft{};GetSystemTimeAsFileTime(&ft);
    ULARGE_INTEGER now{};now.LowPart=ft.dwLowDateTime;now.HighPart=ft.dwHighDateTime;
    auto ms=now.QuadPart/10000-11644473600000ull;
    auto mins=t&&t<ms?(ms-t)/60000:0;
    if(mins<1)return L"刚刚";
    if(mins<60)return std::to_wstring(mins)+L" 分钟前";
    if(mins<1440)return std::to_wstring(mins/60)+L" 小时前";
    return std::to_wstring(mins/1440)+L" 天前";
}
struct Paint {
    Gdiplus::Graphics& g;
    void Box(Rect r,float radius,DWORD bg,DWORD rim=0,float weight=1){
        Gdiplus::GraphicsPath path;
        const float d=std::min({radius*2,r.Width,r.Height});
        path.AddArc(r.X,r.Y,d,d,180,90);path.AddArc(r.GetRight()-d,r.Y,d,d,270,90);
        path.AddArc(r.GetRight()-d,r.GetBottom()-d,d,d,0,90);path.AddArc(r.X,r.GetBottom()-d,d,d,90,90);
        path.CloseFigure();
        Gdiplus::SolidBrush fill{Color(bg)};g.FillPath(&fill,&path);
        if(rim){Gdiplus::Pen pen(Color(rim),weight);g.DrawPath(&pen,&path);}
    }
    void Text(const std::wstring& s,Rect r,float sz=13,DWORD ink=Ink,bool bold=false,bool center=false,bool wrap=false,const wchar_t* family=L"Microsoft YaHei UI"){
        Gdiplus::Font font(family,sz,bold?Gdiplus::FontStyleBold:Gdiplus::FontStyleRegular,Gdiplus::UnitPixel);
        Gdiplus::SolidBrush brush{Color(ink)};Gdiplus::StringFormat sf;
        sf.SetTrimming(Gdiplus::StringTrimmingEllipsisCharacter);
        if(!wrap){sf.SetFormatFlags(Gdiplus::StringFormatFlagsNoWrap);sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);}
        else sf.SetFormatFlags(Gdiplus::StringFormatFlagsLineLimit);
        if(center)sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(s.c_str(),static_cast<int>(s.size()),&font,r,&sf,&brush);
    }
    void Icon(wchar_t ch,Rect r,float size,DWORD color){
        Text(std::wstring(1,ch),r,size,color,false,true,false,L"Segoe MDL2 Assets");
    }
    void Image(const WidgetBitmap& data,Rect r){
        if(!data.width||!data.height)return;
        Gdiplus::Bitmap image(data.width,data.height,data.width*4,PixelFormat32bppPARGB,
            reinterpret_cast<BYTE*>(const_cast<std::uint32_t*>(data.pixels.data())));
        const float k=std::min(r.Width/data.width,r.Height/data.height);
        const float w=data.width*k,h=data.height*k;
        g.DrawImage(&image,Rect(r.X+(r.Width-w)/2,r.Y+(r.Height-h)/2,w,h));
    }
};
}
struct ClipDrawer::Impl {
    HWND window=nullptr,edit=nullptr,target=nullptr;
    HFONT font=nullptr;
    ULONG_PTR token=0;
    std::shared_ptr<IslandToolsData> tools;
    std::vector<std::pair<Rect,int>> hits;
    std::vector<Clip> list;
    std::shared_ptr<const WidgetBitmap> image;
    int filter=0,start=0,selected=0,visible=5,groupStart=0,hot=0,press=0;
    bool interactive=false;
    bool adding=false,preview=false,dragging=false,external=false,shortcut=false,shown=false,ole=false;
    std::wstring search,hint;
    std::uint64_t pressedId=0;
    POINT down{};
    float width=0,height=0,scale=1;
    int left=0,top=0;
    std::chrono::steady_clock::time_point began;
    ULONGLONG pasteDeadline=0;
    LayeredSurface frame;
    bool dirty=true;
    int wheelY=0,wheelX=0;
    using WeakClip=std::weak_ptr<const IslandClip>;
    std::map<WeakClip,bool,std::owner_less<WeakClip>> privacy;
    bool Sensitive(const Clip& c){
        // History entries are immutable. Relabeling or replacing an item
        // creates a new owner, even if it keeps the same numeric ID.
        if(c->kind!=IslandClip::Kind::Text)return false;
        auto [it,fresh]=privacy.try_emplace(c,false);
        if(fresh)it->second=ClipboardSensitive(c->text);
        return it->second;
    }
    DWORD pasteSequence=0,targetPid=0;
    int Px(float v)const{return static_cast<int>(std::lround(v*scale));}
    Clip Current()const{return selected>=0&&selected<static_cast<int>(list.size())?list[selected]:nullptr;}
    void Redraw(){dirty=true;if(shown)InvalidateRect(window,nullptr,FALSE);}
    void Tip(std::wstring text){hint=std::move(text);SetTimer(window,3,2300,nullptr);Redraw();}
    void Find(bool keep=false){
        auto id=keep&&Current()?Current()->id:0;
        selected=0;list.clear();
        for(auto it=privacy.begin();it!=privacy.end();){
            if(it->first.expired())it=privacy.erase(it);
            else ++it;
        }
        if(tools->clipboardEnabled)for(auto& c:tools->history){
            if(filter==5&&!c->favorite)continue;
            if(filter>0&&filter<5&&Category(*c)!=filter)continue;
            if(filter>=6&&c->group!=tools->groups.at(filter-6))continue;
            if(!search.empty()&&!Contains(IslandClipLabel(*c,false),search)&&!Contains(c->group,search)&&
                std::none_of(c->files.begin(),c->files.end(),[&](const auto& file){return Contains(file,search);}))continue;
            if(Sensitive(c))continue;
            if(c->id==id)selected=static_cast<int>(list.size());
            list.push_back(c);
        }
        if(!id)start=0;
        if(preview&&(!Current()||Current()->id!=id)){preview=false;image.reset();}
        Reveal();Redraw();
    }
    void Reveal(){
        start=std::max(0,std::min(start,static_cast<int>(list.size())-visible));
        if(selected<start)start=selected;
        if(selected>=start+visible)start=selected-visible+1;
    }
    void Step(int delta){
        if(list.empty())return;
        const auto next=std::clamp(selected+delta,0,static_cast<int>(list.size())-1);
        if(next==selected)return;
        selected=next;
        Reveal();if(preview)LoadPreview();Redraw();
    }
    void LoadPreview(){
        image.reset();
        auto item=Current();
        if(item&&item->kind==IslandClip::Kind::Image)image=ClipPreview(*item);
    }
    void TogglePreview(){
        if(!Current())return;
        preview=!preview;image.reset();if(preview)LoadPreview();Redraw();
    }
    void GroupMode(bool state){
        adding=state;
        SendMessageW(edit,EM_SETLIMITTEXT,state?24:160,0);
        SendMessageW(edit,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(state?L"分类名称，按回车创建":L"搜索剪贴板"));
        SetWindowTextW(edit,state?L"":search.c_str());SetFocus(edit);
        Redraw();
    }
    void AddGroup(){
        wchar_t name[25]{};GetWindowTextW(edit,name,25);std::wstring text(name);
        const auto a=text.find_first_not_of(L" \r\n\t");
        if(a==text.npos){Tip(L"请输入分类名称");return;}
        text=text.substr(a,text.find_last_not_of(L" \r\n\t")-a+1);
        if(tools->groups.size()>=32){Tip(L"最多可创建 32 个分类");return;}
        for(auto& s:tools->groups)if(!_wcsicmp(s.c_str(),text.c_str())){Tip(L"分类已存在");return;}
        for(auto s:Types)if(!_wcsicmp(s,text.c_str())){Tip(L"请换一个分类名");return;}
        tools->groups.push_back(text);tools->Changed();groupStart=static_cast<int>(tools->groups.size())-1;
        GroupMode(false);Tip(L"已创建分类，拖入卡片即可归类");
    }
    void Resize(){
        POINT pt{};GetCursorPos(&pt);MONITORINFO mi{sizeof(mi)};
        const auto monitor=MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST);
        if(!GetMonitorInfoW(monitor,&mi)||mi.rcWork.right<=mi.rcWork.left||mi.rcWork.bottom<=mi.rcWork.top)
            mi.rcWork={0,0,1280,800};
        const auto& r=mi.rcWork;
        SetWindowPos(window,nullptr,r.left+10,r.top+10,20,20,SWP_NOZORDER|SWP_NOACTIVATE);
        scale=std::min({std::max(96u,GetDpiForWindow(window))/96.f,(r.right-r.left-20)/618.f,(r.bottom-r.top-20)/425.f});
        width=std::min(1100.f,(r.right-r.left)/scale-40);
        height=362;visible=std::clamp(static_cast<int>((width-26)/200),2,5);
        left=(r.left+r.right-Px(width))/2;
        top=std::max<int>(r.top+6,r.bottom-Px(height+64));
        HFONT fresh=CreateFontW(-Px(14),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
        SendMessageW(edit,WM_SETFONT,reinterpret_cast<WPARAM>(fresh),FALSE);
        if(font)DeleteObject(font);font=fresh;
        MoveWindow(edit,Px(width-303),Px(22),Px(220),Px(23),FALSE);
        SetWindowRgn(window,CreateRoundRectRgn(0,0,Px(width)+1,Px(height)+1,Px(42),Px(42)),FALSE);
    }
    void Show(){
        if(shown){Dismiss(true);return;}
        if(!window)return;
        KillTimer(window,2);
        target=GetForegroundWindow();targetPid=0;GetWindowThreadProcessId(target,&targetPid);
        tools->Expire();Resize();
        filter=groupStart=press=hot=0;preview=adding=dragging=false;
        search.clear();hint.clear();SetWindowTextW(edit,L"");
        SendMessageW(edit,EM_SETCUEBANNER,TRUE,reinterpret_cast<LPARAM>(L"搜索剪贴板"));
        SendMessageW(edit,EM_SETLIMITTEXT,160,0);
        Find();shown=true;
        BOOL animate=FALSE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0);
        wheelX=wheelY=0;
        began=std::chrono::steady_clock::now();
        const bool slide=animate&&SetTimer(window,1,15,nullptr);
        SetWindowPos(window,HWND_TOPMOST,left,top+(slide?Px(80):0),Px(width),Px(height),SWP_SHOWWINDOW);
        if(!IsWindowVisible(window))ShowWindow(window,SW_SHOWNOACTIVATE);
        if(interactive){SetForegroundWindow(window);SetFocus(window);}
        Redraw();
    }
    bool ValidTarget()const{
        DWORD pid=0;
        return interactive&&target&&target!=window&&IsWindowVisible(target)&&!IsIconic(target)&&
            GetWindowThreadProcessId(target,&pid)&&pid==targetPid;
    }
    void Dismiss(bool restore){
        if(!shown)return;
        shown=false;press=hot=0;dragging=false;
        if(GetCapture()==window)ReleaseCapture();
        KillTimer(window,1);KillTimer(window,3);
        ShowWindow(window,SW_HIDE);list.clear();image.reset();hits.clear();
        frame.Release();dirty=true;privacy.clear();
        search.clear();SetWindowTextW(edit,L"");
        if(restore&&ValidTarget())SetForegroundWindow(target);
    }
    void Use(bool copyOnly){
        auto item=Current();
        if(!item||!tools->clipboardEnabled||!tools->FindClip(item->id))return;
        auto copy=*item;copy.effect=DROPEFFECT_COPY;
        if(!WriteIslandClipboard(window,copy)){Tip(L"无法复制，请检查文件是否存在或稍后重试");return;}
        pasteSequence=tools->selfCopySequence=GetClipboardSequenceNumber();
        Dismiss(true);
        if(!copyOnly&&ValidTarget()){
            pasteDeadline=GetTickCount64()+520;
            SetTimer(window,2,24,nullptr);
        }
    }
    void Paste(){
        if(GetTickCount64()>pasteDeadline||!ValidTarget()||GetClipboardSequenceNumber()!=pasteSequence){
            KillTimer(window,2);return;
        }
        for(int key:{VK_CONTROL,VK_MENU,VK_SHIFT,VK_LWIN,VK_RWIN})if(GetAsyncKeyState(key)&0x8000)return;
        KillTimer(window,2);
        if(GetForegroundWindow()!=target)return;
        INPUT keys[4]{};
        for(int i=0;i<4;++i){
            keys[i].type=INPUT_KEYBOARD;keys[i].ki.wVk=(i==0||i==3)?VK_CONTROL:'V';
            if(i>=2)keys[i].ki.dwFlags=KEYEVENTF_KEYUP;
        }
        SendInput(4,keys,sizeof(INPUT));
    }

    void Draw(Paint& p){
        hits.clear();
        auto button=[&](Rect r,int id,const std::wstring& text,bool selectedTab=false){
            hits.emplace_back(r,id);
            if(selectedTab||hot==id)p.Box(r,10,selectedTab?Blue:0xddd9e9fb);
            p.Text(text,r,12.5f,selectedTab?White:Muted,selectedTab,true);
        };
        auto icon=[&](Rect r,int id,wchar_t ch,DWORD ink=Muted){
            hits.emplace_back(r,id);
            if(hot==id)p.Box(r,9,0xffe1ebf9);
            p.Icon(ch,r,16,ink);
        };
        p.Box({.5f,.5f,width-1,height-1},21,0xe9f1f5fb,0xfaffffff);
        p.Box({18,15,35,35},11,Blue);
        p.Icon(0xe77f,{18,15,35,35},19,White);
        p.Text(L"剪贴板",{62,13,82,36},19,Ink,true);
        p.Text(std::to_wstring(list.size())+L" 项",{143,16,71,32},13,Muted);
        p.Box({width-340,14,271,37},12,White,adding?Blue:0x25869ab8);
        p.Icon(adding?0xe710:0xe721,{width-337,14,35,37},15,Muted);
        icon({width-53,15,34,34},CloseBtn,0xe711);
        const float tab=std::min(69.f,(width-48)/6.f);
        p.Box({18,62,tab*6+6,35},12,0xbbdfe6f1);
        for(int i=0;i<6;++i)button({21+tab*i,65,tab,29},Filter+i,Types[i],filter==i);
        if(width>730)p.Text(adding?L"回车创建分类   ·   Esc 取消":L"Alt + V    唤出或收起",{width-242,61,218,36},12,Muted,false,true);
        float x=19;
        if(groupStart>0){icon({x,104,26,29},GroupLeft,0xe76b);x+=30;}
        int last=groupStart;
        for(;last<static_cast<int>(tools->groups.size());++last){
            const auto& name=tools->groups[last];float w=29;
            for(auto c:name)w+=c<128?7.f:13.f;
            w=std::min(158.f,w);
            if(x+w>width-147)break;
            Rect r{x,104,w,29};const bool on=filter==6+last||hot==Group+last;
            p.Box(r,9,on?0xffd6eaff:0xaaffffff,on?0xff78b3fa:0x267c91ab);
            p.Text(name,{x+5,104,w-10,29},12.5f,on?Blue:Muted,on,true);
            hits.emplace_back(r,Group+last);x+=w+7;
        }
        if(last<static_cast<int>(tools->groups.size()))icon({width-143,104,27,29},GroupRight,0xe76c);
        button({width-111,104,94,29},Add,adding?L"确认创建":L"＋ 新建分类",adding);
        auto item=Current();
        if(!item){
            const bool enabled=tools->clipboardEnabled;
            p.Icon(0xe8c8,{width/2-23,168,46,46},32,0xff839dbd);
            p.Text(!enabled?L"剪贴板历史已关闭":search.empty()?L"这里还没有内容":L"没有匹配的记录",{20,216,width-40,31},17,Ink,true,true);
            p.Text(!enabled?L"在灵动岛的「工具」中启用剪贴板历史":filter>=6?L"回到「全部」，将卡片拖到分类名称上":L"复制文字、截图或文件后，按 Alt + V 在这里查看",{20,250,width-40,25},13,Muted,false,true);
        }else if(preview){
            p.Box({18,143,width-36,166},15,White,0x448aa5bf);
            if(image)p.Image(*image,{35,150,width-70,152});
            else{
                std::wstring text=item->text;
                if(item->kind==IslandClip::Kind::Files)for(auto& path:item->files){text+=path+L"\n";if(text.size()>4000)break;}
                p.Text(text.substr(0,4000),{35,156,width-70,141},15,Ink,false,false,true);
            }
            hits.emplace_back(Rect{18,143,width-36,166},Preview);
        }else{
            const float step=(width-26)/visible;
            const DWORD inks[]={Ink,0xff2469d8,0xffa14daf,0xffb96a18,0xff08866e};
            const wchar_t glyphs[]={0,0xe8a5,0xeb9f,0xe8b7,0xe71b};
            for(int slot=0;slot<visible&&start+slot<static_cast<int>(list.size());++slot){
                auto c=list[start+slot];int kind=Category(*c);
                float xx=18+slot*step,ww=step-10,yy=hot==Card+slot?141.f:144.f;
                const bool active=start+slot==selected;
                Rect r{xx,yy,ww,164};
                p.Box({xx,yy+3,ww,164},16,0x0f243960);
                p.Box(r,16,White,active?Blue:0x24839abc,active?2.f:1.f);
                hits.emplace_back(r,Card+slot);
                p.Box({xx+12,yy+12,26,26},8,0x14000000|(inks[kind]&0xffffff));
                p.Icon(glyphs[kind],{xx+12,yy+12,26,26},14,inks[kind]);
                p.Text(Types[kind],{xx+45,yy+9,ww-85,31},12.5f,inks[kind],true);
                icon({xx+ww-41,yy+8,32,32},Star+slot,c->favorite?0xe735:0xe734,c->favorite?0xffeb9900:0xff94a4bb);
                if(kind==2&&c->thumbnail)p.Image(*c->thumbnail,{xx+14,yy+45,ww-28,79});
                else{
                    std::wstring label=c->text.substr(0,480);
                    if(kind==3){
                        for(auto& path:c->files){
                            label+=std::filesystem::path(path).filename().wstring()+L"\n";
                            if(label.size()>480)break;
                        }
                    }
                    p.Text(label,{xx+14,yy+46,ww-28,81},14,kind==4?0xff176d91:Ink,false,false,true);
                }
                const auto detail=!c->group.empty()?c->group:kind==2?std::to_wstring(c->imageWidth)+L" × "+std::to_wstring(c->imageHeight):
                    kind==3?std::to_wstring(c->files.size())+L" 个文件":std::to_wstring(c->text.size())+L" 字";
                p.Text(detail,{xx+12,yy+130,ww-99,26},11.5f,c->group.empty()?Muted:Blue);
                p.Text(Age(c->lastCopy),{xx+ww-87,yy+130,82,26},11.5f,Muted,false,true);
            }
        }
        const std::wstring note=dragging?L"拖到分类名称上归类  ·  拖出抽屉复制到其他应用":
            !hint.empty()?hint:adding?L"输入分类名称后按回车":!shortcut?L"快捷键不可用，仍可从 Dock 或灵动岛打开":
            width>=900?L"单击粘贴    ·    拖到分类或其他应用    ·    右键更多    ·    ← → 选择":L"单击粘贴   ·   拖动归类   ·   右键更多";
        p.Text(note,{19,316,width-341,36},12.2f,dragging?Blue:Muted);
        if(item){
            button({width-324,319,96,30},Preview,preview?L"收起预览":L"空格 预览");
            button({width-225,319,80,30},Copy,L"仅复制");
            icon({width-143,318,30,31},Previous,0xe76b);
            p.Text(std::to_wstring(selected+1)+L" / "+std::to_wstring(list.size()),{width-114,318,71,31},11.5f,Muted,false,true);
            icon({width-46,318,30,31},Next,0xe76c);
        }
    }
    void Render(HDC print=nullptr){
        PAINTSTRUCT ps{};auto dc=print?print:BeginPaint(window,&ps);
        if(shown&&width>0){
            int w=Px(width),h=Px(height);
            if(frame.EnsureSize(w,h)){
                if(dirty){
                    GdiFlush(); // previous BitBlt may still reference these DIB bits
                    Gdiplus::Bitmap bitmap(w,h,w*4,PixelFormat32bppPARGB,reinterpret_cast<BYTE*>(frame.Pixels()));
                    Gdiplus::Graphics graphics(&bitmap);graphics.Clear(Color(0x00000000));
                    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
                    graphics.ScaleTransform(scale,scale);Paint p{graphics};Draw(p);
                    dirty=false;
                }
                BitBlt(dc,0,0,w,h,frame.Dc(),0,0,SRCCOPY);
            }
        }
        if(!print)EndPaint(window,&ps);
    }

    int Hit(POINT at){
        for(auto it=hits.rbegin();it!=hits.rend();++it)
            if(it->first.Contains(at.x/scale,at.y/scale))return it->second;
        return 0;
    }
    void Label(Clip item,int id){
        if(!item)return;
        if(id==Filter+5)tools->LabelClip(item->id,!item->favorite,item->group);
        else if(id==Filter)tools->LabelClip(item->id,item->favorite,L"");
        else if(id>=Group&&id<Group+static_cast<int>(tools->groups.size())){
            tools->LabelClip(item->id,item->favorite,tools->groups[id-Group]);
            Tip(L"已归入「"+tools->groups[id-Group]+L"」");
        }
        Find(true);
    }
    void Click(int id){
        if(adding&&id!=Add&&id!=CloseBtn){GroupMode(false);return;}
        if(id==CloseBtn)Dismiss(true);
        else if(id==Next||id==Previous)Step(id==Next?1:-1);
        else if(id==Copy)Use(true);
        else if(id==Preview)TogglePreview();
        else if(id==Add){if(adding)AddGroup();else GroupMode(true);}
        else if(id==GroupLeft||id==GroupRight){groupStart=std::clamp(groupStart+(id==GroupLeft?-1:1),0,std::max(0,static_cast<int>(tools->groups.size())-1));Redraw();}
        else if(id>=Star){selected=start+id-Star;Label(Current(),Filter+5);}
        else if(id>=Card){selected=start+id-Card;Use(false);}
        else if(id>=Filter){
            filter=id>=Group?6+id-Group:id-Filter;
            preview=false;image.reset();Find();
        }
    }
    void Menu(POINT at){
        const int id=Hit(at);
        if(id<Card&&!preview)return;
        if(!preview)selected=start+(id>=Star?id-Star:id-Card);
        const auto item=Current();if(!item)return;
        Redraw();HMENU menu=CreatePopupMenu();if(!menu)return;
        AppendMenuW(menu,MF_STRING,1,L"粘贴");
        AppendMenuW(menu,MF_STRING,2,L"仅复制");
        AppendMenuW(menu,MF_STRING,3,item->favorite?L"取消收藏":L"收藏");
        AppendMenuW(menu,MF_STRING,4,preview?L"收起预览":L"预览");
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        if(!item->group.empty())AppendMenuW(menu,MF_STRING,5,L"移出分类");
        int index=Group;
        for(auto& name:tools->groups)AppendMenuW(menu,MF_STRING|(item->group==name?MF_CHECKED:0),index++,name.c_str());
        AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
        AppendMenuW(menu,MF_STRING,6,L"删除此条记录");
        ClientToScreen(window,&at);
        const auto result=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY|TPM_RIGHTBUTTON,at.x,at.y,0,window,nullptr);
        DestroyMenu(menu);
        if(!shown||Current()!=item)return;
        if(result==1||result==2)Use(result==2);
        else if(result==3)Label(item,Filter+5);
        else if(result==4)TogglePreview();
        else if(result==5)Label(item,Filter);
        else if(result==6){tools->RemoveClip(item->id);Find();}
        else if(result>=Group)Label(item,result);
    }
    void Mouse(UINT msg,POINT at){
        int id=Hit(at);
        if(msg==WM_RBUTTONUP){Menu(at);return;}
        if(msg==WM_LBUTTONDOWN){
            press=id;down=at;dragging=false;
            if(press>=Card&&press<Star){
                selected=start+press-Card;pressedId=Current()?Current()->id:0;
                Redraw();
            }
            SetCapture(window);return;
        }
        if(msg==WM_MOUSEMOVE){
            if(hot!=id){hot=id;Redraw();}
            if(press>=Card&&press<Star){
                if(!dragging&&(abs(at.x-down.x)>Px(5)||abs(at.y-down.y)>Px(5))){dragging=true;Redraw();}
                if(dragging){
                    SetCursor(LoadCursorW(nullptr,IDC_SIZEALL));
                    if(at.x<0||at.x>Px(width)||at.y<0||at.y>Px(height)){
                        auto dragged=tools->FindClip(pressedId);
                        press=0;dragging=false;ReleaseCapture();
                        if(dragged&&ole){
                            external=true;DragIslandClip(window,*dragged);external=false;
                            Dismiss(false);
                        }
                    }
                }
            }
            return;
        }
        if(msg==WM_LBUTTONUP){
            const int was=press;const bool moving=dragging;
            press=0;dragging=false;if(GetCapture()==window)ReleaseCapture();
            if(moving)Label(tools->FindClip(pressedId),id);
            else if(was==id&&(!(id>=Card&&id<Star)||(Current()&&Current()->id==pressedId)))Click(id);
            Redraw();
        }
    }
    bool Key(WPARAM k){
        if(k==VK_ESCAPE){
            if(adding)GroupMode(false);
            else if(preview)TogglePreview();
            else if(!search.empty())SetWindowTextW(edit,L"");
            else Dismiss(true);
            return true;
        }
        if(k==VK_RETURN){
            if(adding)AddGroup();else Use((GetKeyState(VK_CONTROL)&0x8000)!=0);
            return true;
        }
        if(adding)return false;
        if(k==VK_SPACE&&(preview||search.empty()||(GetKeyState(VK_CONTROL)&0x8000))){TogglePreview();return true;}
        if(k==VK_UP||k==VK_DOWN||((k==VK_LEFT||k==VK_RIGHT)&&(preview||search.empty()))){
            Step(k==VK_UP||k==VK_LEFT?-1:1);return true;
        }
        if(k>='1'&&k<='9'&&(GetKeyState(VK_CONTROL)&0x8000)){
            if(k-'1'<list.size()){selected=static_cast<int>(k-'1');Use(false);}return true;
        }
        return false;
    }
    static LRESULT CALLBACK EditProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR ref){
        auto& self=*reinterpret_cast<Impl*>(ref);
        if(m==WM_MOUSEWHEEL||m==WM_MOUSEHWHEEL)return self.Event(self.window,m,w,l);
        if(m==WM_KEYDOWN&&self.Key(w))return 0;
        if(m==WM_CHAR&&(w==VK_ESCAPE||w==VK_RETURN||(w==VK_SPACE&&!self.adding&&(self.preview||self.search.empty()))))return 0;
        return DefSubclassProc(h,m,w,l);
    }
    static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<Impl*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(m==WM_NCCREATE){
            self=static_cast<Impl*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if(self)return self->Event(h,m,w,l);
        return DefWindowProcW(h,m,w,l);
    }
    LRESULT Event(HWND h,UINT m,WPARAM w,LPARAM l){
        switch(m){
        case WM_HOTKEY:if(w==78)Show();return 0;
        case WM_CLOSE:Dismiss(true);return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PRINTCLIENT:Render(reinterpret_cast<HDC>(w));return 0;
        case WM_PAINT:Render();return 0;
        case WM_CTLCOLOREDIT:{
            auto dc=reinterpret_cast<HDC>(w);SetTextColor(dc,RGB(23,37,60));SetBkColor(dc,RGB(255,255,255));
            return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));}
        case WM_ACTIVATE:
            if(interactive&&LOWORD(w)==WA_INACTIVE&&!external)Dismiss(false);
            break;
        case WM_KEYDOWN:if(Key(w))return 0;break;
        case WM_COMMAND:if(HIWORD(w)==EN_CHANGE&&shown&&!adding){
            wchar_t query[161]{};GetWindowTextW(edit,query,161);search=query;Find();
        }return 0;
        case WM_LBUTTONDOWN:case WM_LBUTTONUP:case WM_MOUSEMOVE:case WM_RBUTTONUP:
            Mouse(m,{GET_X_LPARAM(l),GET_Y_LPARAM(l)});return 0;
        case WM_CAPTURECHANGED:press=0;dragging=false;return 0;
        case WM_MOUSEWHEEL:case WM_MOUSEHWHEEL:{
            const bool horizontal=m==WM_MOUSEHWHEEL;
            int& rest=horizontal?wheelX:wheelY;
            rest+=(horizontal?1:-1)*GET_WHEEL_DELTA_WPARAM(w);
            const int steps=rest/WHEEL_DELTA;
            rest%=WHEEL_DELTA;
            if(steps)Step(steps);
            return 0;
        }
        case WM_SETCURSOR:if(LOWORD(l)==HTCLIENT&&hot){SetCursor(LoadCursorW(nullptr,IDC_HAND));return TRUE;}break;
        case RefreshMessage:if(shown&&!dragging&&!external)Find(true);return 0;
        case WM_TIMER:
            if(w==1){
                const auto elapsed=std::chrono::duration<float>(std::chrono::steady_clock::now()-began).count();
                const float u=1.f-std::min(1.f,elapsed/.215f);
                if(u==0)KillTimer(h,1);
                if(shown)SetWindowPos(h,nullptr,left,top+Px(80*u*u*u*(3-2*u)),0,0,SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOZORDER);
            }else if(w==2)Paste();
            else if(w==3){KillTimer(h,3);hint.clear();Redraw();}
            return 0;
        }
        return DefWindowProcW(h,m,w,l);
    }
    bool Start(HINSTANCE instance,bool hotkey){
        USEROBJECTFLAGS flags{};DWORD needed=0;
        interactive=GetUserObjectInformationW(GetProcessWindowStation(),UOI_FLAGS,&flags,sizeof(flags),&needed)&&(flags.dwFlags&WSF_VISIBLE);
        ole=SUCCEEDED(OleInitialize(nullptr));
        Gdiplus::GdiplusStartupInput init;
        if(Gdiplus::GdiplusStartup(&token,&init,nullptr)!=Gdiplus::Ok)return false;
        WNDCLASSW wc{};wc.lpfnWndProc=Proc;wc.hInstance=instance;wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        wc.lpszClassName=L"CoveClipboardDrawer";
        if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
        window=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"泊岸剪贴板",WS_POPUP|WS_CLIPCHILDREN,
            0,0,1,1,nullptr,nullptr,instance,this);
        if(!window)return false;
        MARGINS margins{-1,-1,-1,-1};DwmExtendFrameIntoClientArea(window,&margins);
        int backdrop=3;DwmSetWindowAttribute(window,static_cast<DWMWINDOWATTRIBUTE>(38),&backdrop,sizeof(backdrop));
        edit=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,0,0,1,1,window,nullptr,instance,nullptr);
        if(!edit||!SetWindowSubclass(edit,EditProc,1,reinterpret_cast<DWORD_PTR>(this)))return false;
        shortcut=!hotkey||RegisterHotKey(window,78,MOD_ALT|MOD_NOREPEAT,'V');
        return shortcut;
    }
    ~Impl(){
        if(shortcut&&interactive)UnregisterHotKey(window,78);
        if(window)DestroyWindow(window);
        if(font)DeleteObject(font);
        if(token)Gdiplus::GdiplusShutdown(token);
        if(ole)OleUninitialize();
    }
};
ClipDrawer::ClipDrawer()=default;
ClipDrawer::~ClipDrawer()=default;
bool ClipDrawer::Start(HINSTANCE module,std::shared_ptr<IslandToolsData> data,bool hotkey){
    if(impl)return impl->shortcut;
    impl=std::make_unique<Impl>();impl->tools=std::move(data);
    const bool result=impl->Start(module,hotkey);
    if(!impl->edit)impl.reset();
    return result;
}
HWND ClipDrawer::Handle() const{return impl?impl->window:nullptr;}
void ClipDrawer::Toggle(){if(impl)impl->Show();}
void ClipDrawer::Refresh(){if(impl&&impl->shown)PostMessageW(impl->window,RefreshMessage,0,0);}
void ClipDrawer::Stop(){impl.reset();}
}
