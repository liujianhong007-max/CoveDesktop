#include "platform/windows/cove_manager.h"
#include "platform/windows/lume_resource.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <future>
#include <deque>
#include <objidl.h>
#include <dwmapi.h>
#include <windowsx.h>
using std::min;
using std::max;
#include <gdiplus.h>
namespace lume::platform::windows {
namespace {
using namespace Gdiplus;
using Row=ControlRow;
constexpr wchar_t WindowClass[]=L"Cove.Native.Manager";
constexpr UINT RedrawData=WM_APP+379;
struct Tab {const wchar_t* text; const wchar_t* glyph; unsigned color;};
constexpr Tab tabs[]={
 {L"概览",L"\uE80F",0x2286f3},{L"壁纸",L"\uEB9F",0x219a98},{L"桌面组件",L"\uECA5",0xef8239},
 {L"布局方案",L"\uE8A9",0x9771df},{L"桌面收纳",L"\uE8B7",0x399de3},{L"Dock 栏",L"\uE7F4",0x2d83ec},
 {L"顶部菜单栏",L"\uE737",0x667891},{L"灵动岛",L"\uEA8F",0x353c4a},{L"任务栏",L"\uE7F5",0x2eafa2},
 {L"图标隐藏",L"\uED1A",0x8f72cf},{L"设置",L"\uE713",0x7c8798},
 {L"待办中心",L"\uE9D5",0x16a680},{L"鼠标与小猫",L"\uE962",0xb86cc4}
};
constexpr unsigned ink=0x1d283a,secondary=0x59677c,blue=0x087bee;
Color rgb(unsigned n){return Color(0xff000000u|n);}
void shape(GraphicsPath& p,RectF b,float radius){
    const float d=min(min(b.Width,b.Height),radius*2);
    p.AddArc(b.X,b.Y,d,d,180,90);p.AddArc(b.GetRight()-d,b.Y,d,d,270,90);
    p.AddArc(b.GetRight()-d,b.GetBottom()-d,d,d,0,90);p.AddArc(b.X,b.GetBottom()-d,d,d,90,90);p.CloseFigure();
}
void box(Graphics& g,RectF b,float r,unsigned col) {
    GraphicsPath p;shape(p,b,r);SolidBrush brush(rgb(col));g.FillPath(&brush,&p);
}
void label(Graphics& g,const std::wstring& s,RectF b,float sz,unsigned col=ink,bool bold=false,int align=0,bool glyph=false) {
    if(s.empty()||b.Width<=0)return;
    Font f(glyph?L"Segoe MDL2 Assets":L"Microsoft YaHei UI",sz,bold?FontStyleBold:FontStyleRegular,UnitPixel);
    StringFormat fmt;fmt.SetFormatFlags(StringFormatFlagsNoWrap);fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    fmt.SetAlignment(static_cast<StringAlignment>(align));fmt.SetLineAlignment(StringAlignmentCenter);
    SolidBrush brush(rgb(col));g.DrawString(s.c_str(),-1,&f,b,&fmt,&brush);
}
}
struct CoveManager::View {
    HWND hwnd{};
    ULONG_PTR gdip{};
    Pane page=Pane::Home;
    Builder build;
    HCURSOR preview=nullptr;
    RectF previewArea;
    std::wstring previewPath;
    void Preview(const std::wstring& path){
        if(path==previewPath)return;
        if(preview){
            if(GetCursor()==preview)SetCursor(LoadCursorW(nullptr,IDC_ARROW));
            DestroyCursor(preview);preview=nullptr;
        }
        previewPath=path;
        if(!path.empty())preview=LoadCursorFromFileW(path.c_str());
    }
    NativeScreen screen;
    std::map<std::wstring,std::unique_ptr<Bitmap>> photos;
    struct Hit { RectF rect; Row::Run run; int strip=-1; size_t index=0; };
    std::map<Pane,float> offsets;
    std::vector<Hit> hits;
    float scale=1,scroll=0,limit=0;
    int hover=-1,down=-1,key=-1;
    bool pending=false,tracking=false,busy=false;
    int HitAt(float x,float y)const{
        for(int i=static_cast<int>(hits.size())-1;i>=0;--i)
            if(hits[i].rect.Contains(x,y))return i;
        return -1;
    }
    void Invalidate(){if(hwnd)InvalidateRect(hwnd,nullptr,FALSE);}
    void Load(){
        pending=false;
        if(!hwnd||!build)return;
        if(busy||down>=0){SetTimer(hwnd,2,160,nullptr);return;}
        try{screen=build(page);}catch(...){
            screen={};screen.rows.emplace_back(Row::Info,L"暂时无法读取设置",L"请重新选择左侧项目");
        }
        const auto pointer=std::find_if(screen.rows.begin(),screen.rows.end(),[](const Row& r){return r.kind==Row::Action&&!r.art.empty();});
        Preview(page==Pane::Pointer&&pointer!=screen.rows.end()?pointer->art:L"");
        hits.clear();hover=key=-1;Invalidate();
    }
    void Go(Pane p){
        offsets[page]=scroll;
        scroll=offsets[p];page=p;hits.clear();
        photos.clear();recent.clear();pendingName.clear();
        Load();
    }
    void Activate(int i){
        if(i<0||i>=static_cast<int>(hits.size())||busy)return;
        auto action=hits[i].run;
        if(!action)return;
        busy=true;
        try{action();}catch(...){MessageBeep(MB_ICONWARNING);}
        busy=false;
        if(hwnd){
            KillTimer(hwnd,2);
            Load();
        }
    }
    // Only one decode in flight. Start the next from the visible grid after
    // repainting so scrolling never queues a directory of full-size images.
    std::future<std::unique_ptr<Bitmap>> pendingPhoto;
    std::wstring pendingName;
    std::deque<std::wstring> recent;
    static std::unique_ptr<Bitmap> DecodePhoto(const std::wstring& name,bool hero){
        std::unique_ptr<Bitmap> photo;
            std::wstring path(32768,L'\0');
            const auto n=GetModuleFileNameW(nullptr,path.data(),static_cast<DWORD>(path.size()));
            path.resize(n);path.resize(path.find_last_of(L'\\')+1);
            path+=L"ui\\assets\\cove\\"+name+L".jpg";
            if(name.rfind(L"file:",0)==0)path=name.substr(5);
            std::unique_ptr<Bitmap> image(Bitmap::FromFile(path.c_str()));
            if(image&&image->GetWidth()&&image->GetHeight()){
                const float ratio=min(1.f,(hero?1280.f:480.f)/max(image->GetWidth(),image->GetHeight()));
                const int width=max(1,int(image->GetWidth()*ratio)),height=max(1,int(image->GetHeight()*ratio));
                photo=std::make_unique<Bitmap>(width,height,PixelFormat32bppPARGB);
                Graphics target(photo.get());target.SetInterpolationMode(InterpolationModeHighQualityBilinear);
                target.DrawImage(image.get(),0,0,width,height);
            }
        return photo;
    }
    void CompletePhoto(){
        if(!pendingPhoto.valid()||pendingPhoto.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
        KillTimer(hwnd,3);
        std::unique_ptr<Bitmap> ready;
        try{ready=pendingPhoto.get();}catch(...){}
        if(page==Pane::Wallpaper&&!pendingName.empty()){
            while(recent.size()>=36){photos.erase(recent.front());recent.pop_front();}
            recent.push_back(pendingName);photos[pendingName]=std::move(ready);
            Invalidate();
        }
        pendingName.clear();
    }
    void Photo(Graphics& g,RectF b,const std::wstring& name){
        if(name.empty()){box(g,b,14,0x345373);label(g,L"▷",{b.X+14,b.Y+11,30,30},21,0xd9ebff);return;}
        if(!photos.count(name)){
            if(name.rfind(L"file:",0)==0){
                if(!pendingPhoto.valid()){
                    try{
                        pendingName=name;
                        pendingPhoto=std::async(std::launch::async,&DecodePhoto,name,false);
                    }catch(...){photos[name]=nullptr;}
                }
                SetTimer(hwnd,3,32,nullptr);
                box(g,b,14,0x385670);return;
            }
            photos[name]=DecodePhoto(name,page==Pane::Home);
        }
        auto& photo=photos[name];
        box(g,b,14,0x264e76);
        if(!photo||!photo->GetWidth()||!photo->GetHeight())return;
        const auto saved=g.Save();GraphicsPath mask;shape(mask,b,14);g.SetClip(&mask,CombineModeIntersect);
        const float w=static_cast<float>(photo->GetWidth()),h=static_cast<float>(photo->GetHeight());
        const float k=max(b.Width/w,b.Height/h);
        g.DrawImage(photo.get(),b,(w-b.Width/k)/2,(h-b.Height/k)/2,b.Width/k,b.Height/k,UnitPixel);
        LinearGradientBrush shade(b,Color(3,0,0,0),Color(194,6,16,35),LinearGradientModeVertical);
        g.FillRectangle(&shade,b);g.Restore(saved);
    }
    void Paint(Graphics& g,float width,float height){
        g.ScaleTransform(scale,scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.Clear(rgb(0xf6f7fa));hits.clear();previewArea=RectF();
        const float side=width<770?164.f:196.f,x=side+26,content=width-x-26;
        auto hot=[&](RectF r,Row::Run run){
            if(!run)return false;
            hits.push_back({r,std::move(run)});
            const auto i=static_cast<int>(hits.size())-1;
            return i==hover||i==key;
        };
        SolidBrush sb(rgb(0xeceff4));g.FillRectangle(&sb,0.f,0.f,side,height);
        SolidBrush rule(rgb(0xdfe4ec));g.FillRectangle(&rule,side,0.f,1.f,height);
        for(int i=0;i<3;++i){
            const float cx=16.f+i*22.f;
            const bool h=hot({cx-3,14,20,24},[this,i]{
                if(!i)SendMessageW(hwnd,WM_CLOSE,0,0);
                else ShowWindow(hwnd,i==1?SW_MINIMIZE:IsZoomed(hwnd)?SW_RESTORE:SW_MAXIMIZE);
            });
            box(g,{cx,19,14,14},7,i==0?0xff6059:i==1?0xffbc34:0x2dc94c);
            if(h)label(g,i==0?L"×":i==1?L"−":L"+",{cx-2,14,18,22},13,0x543c34,true,1);
        }
        const float step=min(43.f,(height-102)/13);
        float y=65;
        for(int k=0;k<13;++k){
            const int i=k==12?10:k>=10?k+1:k;
            const auto tab=static_cast<Pane>(i);
            if(i==1||i==5)y+=10;
            if(i==10)y=height-step-13;
            const auto& t=tabs[i];const RectF r(10,y,side-20,step-3);
            const bool active=tab==page,h=hot(r,[this,tab]{Go(tab);});
            if(active||h)box(g,r,10,active?blue:0xdde4ed);
            const RectF tile(20,y+(step-27)/2,24,24);
            if(!active)box(g,tile,6,t.color);
            label(g,t.glyph,tile,15,0xffffff,false,1,true);
            label(g,t.text,{52,y,side-68,step-3},14,active?0xffffff:ink,active);
            y+=step;
        }
        label(g,tabs[static_cast<int>(page)].text,{x,12,content-164,46},23,ink,true);
        if(screen.advanced){
            RectF more(width-162,19,136,32);
            bool h=hot(more,screen.advanced);box(g,more,10,h?0xd6e7fe:0xe6edf7);
            label(g,screen.advancedName+L"   ›",more,13,0x1063bd,true,1);
        }
        auto saved=g.Save();
        const float top=68,available=height-top-12;
        g.SetClip(RectF(side+2,top,width-side-3,available));
        float line=top-scroll;
        const int cols=content>=760?4:content>=505?3:2;
        const float tileWidth=(content+12)/cols-12;
        int column=0;
        auto endGrid=[&]{if(column){line+=136;column=0;}};
        for(const auto& item:screen.rows){
            if(item.kind==Row::Choices||item.kind==Row::Days){
                endGrid();
                const bool days=item.kind==Row::Days;
                const int per=days?7:min(int(item.choices.size()),max(2,int(content/87)));
                if(per==0)continue;
                const float cell=(content+5)/per, stepH=days?36.f:39.f;
                const float start=line;
                for(size_t j=0;j<item.choices.size();++j){
                    const auto& opt=item.choices[j];
                    RectF part(x+float(j%per)*cell,start+float(j/per)*stepH,cell-5,stepH-5);
                    if(part.GetBottom()<=top||part.Y>=top+available||opt.text.empty())continue;
                    RectF target=part;target.Intersect(RectF(x,top,content,available));
                    const bool over=hot(target,opt.run);
                    if(item.reorder&&opt.run){hits.back().strip=int(&item-screen.rows.data());hits.back().index=j;}
                    const bool moving=down>=0&&down<int(hits.size())&&item.reorder&&hits[down].strip==int(&item-screen.rows.data());
                    if(opt.run)box(g,part,10,over&&moving?0x51a8ff:opt.selected?blue:over?0xd9ebff:0xffffff);
                    label(g,opt.text,part,days?12.f:13.f,opt.selected||(over&&moving)?0xffffff:opt.run?ink:secondary,opt.selected,1);
                }
                line+=stepH*float((item.choices.size()+per-1)/per)+5;continue;
            }
            const bool card=item.kind==Row::Picture||item.kind==Row::Plan;
            if(!card)endGrid();
            const float rowH=card?124.f:item.kind==Row::Hero?103.f:item.kind==Row::Group?36.f:item.note.empty()?49.f:62.f;
            const RectF area(x+column*(tileWidth+12),line,card?tileWidth:content,rowH);
            if(card){if(++column==cols){column=0;line+=136;}}else line+=rowH+(item.kind==Row::Group?1:7);
            if(area.GetBottom()<=top||area.Y>=top+available)continue;
            RectF hit=area;hit.Intersect(RectF(x,top,content,available));
            if(item.kind==Row::Group){label(g,item.title,{x+3,area.Y,content-4,rowH},13,secondary,true);continue;}
            const bool h=hot(hit,item.run);
            if(card||item.kind==Row::Hero){
                if(item.kind==Row::Plan){
                    box(g,area,14,item.on?0x126cdb:h?0x496f94:0x375771);
                    for(auto r:item.blocks){
                        box(g,{area.X+9+(area.Width-18)*r.left/2560.f,area.Y+8+74*r.top/1440.f,
                               max(3.f,(area.Width-18)*r.right/2560.f),max(2.f,74*r.bottom/1440.f)},3,0xc8e5ef);
                    }
                }else Photo(g,area,item.art);
                const bool hero=item.kind==Row::Hero;
                const float pad=hero?22.f:12.f;
                label(g,item.title,{area.X+pad,area.GetBottom()-(hero?77.f:50.f),area.Width-2*pad,hero?40.f:25.f},hero?25.f:15.f,0xffffff,true);
                label(g,item.note,{area.X+pad,area.GetBottom()-(hero?40.f:26.f),area.Width-2*pad,20},hero?13.f:11.5f,0xeaf5ff);
                if(item.detail){
                    RectF r(area.GetRight()-36,area.Y+8,28,28),touch=r;touch.Intersect(hit);
                    const bool edit=hot(touch,item.detail);
                    box(g,r,14,edit||item.included?blue:0x263850);
                    label(g,item.included?L"✓":L"+",r,19,0xffffff,true,1);
                }
                if(h||item.on){GraphicsPath border;shape(border,area,14);Pen p(rgb(blue),3);g.DrawPath(&p,&border);}
                continue;
            }
            box(g,area,12,h?0xeaf2fd:0xffffff);
            if(page==Pane::Pointer&&!item.art.empty()){
                previewArea=hit;
                if(preview){
                    auto dc=g.GetHDC();
                    DrawIconEx(dc,int((area.GetRight()-63)*scale),int((area.Y+13)*scale),preview,int(32*scale),int(32*scale),0,nullptr,DI_NORMAL);
                    g.ReleaseHDC(dc);
                }else label(g,L"加载失败",{area.GetRight()-94,area.Y,90,rowH},12,secondary);
            }
            const float left=x+17;
            label(g,item.title,{left,area.Y+(item.note.empty()?0.f:6.f),content-115,item.note.empty()?rowH:26.f},14,ink,true);
            if(!item.note.empty())label(g,item.note,{left,area.Y+31,content-113,22},12,secondary);
            float right=area.GetRight()-16,cy=area.Y+rowH/2;
            if(item.detail){
                RectF r(right-82,cy-16,32,32);
                RectF touch=r;touch.Intersect(hit);
                if(hot(touch,item.detail))box(g,r,9,0xd6e7ff);
                label(g,L"\uE713",r,16,secondary,false,1,true);
            }
            if(item.kind==Row::Switch){
                box(g,{right-39,cy-11,39,22},11,item.on?blue:0xc4cbd5);
                box(g,{right-(item.on?20.f:37.f),cy-9,18,18},9,0xffffff);
            }else if(item.run)label(g,L"\uE76C",{right-21,cy-13,22,26},13,secondary,false,1,true);
        }
        endGrid();g.Restore(saved);
        limit=max(0.f,line+scroll-top-available+4);
        if(scroll>limit){scroll=limit;Invalidate();}
        if(limit>0){
            const float thumb=max(32.f,available*available/(available+limit));
            box(g,{width-10,top+(available-thumb)*scroll/limit,4,thumb},2,0xbac4d2);
        }
        if(key>=0&&key<static_cast<int>(hits.size())){GraphicsPath focus;shape(focus,hits[key].rect,9);Pen pen(rgb(0x124faa),2);g.DrawPath(&pen,&focus);}
    }

    void Scroll(float distance){
        scroll=std::clamp(scroll+distance,0.f,limit);hover=key=down=-1;Invalidate();
    }
    LRESULT Message(HWND w,UINT msg,WPARAM wp,LPARAM lp){
        auto pos=[&]{return HitAt(GET_X_LPARAM(lp)/scale,GET_Y_LPARAM(lp)/scale);};
        switch(msg){
        case WM_SETCURSOR:
            if(preview&&LOWORD(lp)==HTCLIENT){
                POINT pt{};GetCursorPos(&pt);ScreenToClient(w,&pt);
                if(previewArea.Contains(pt.x/scale,pt.y/scale)){SetCursor(preview);return TRUE;}
            }
            break;
        case WM_NCCALCSIZE:if(wp)return 0;break;
        case WM_GETMINMAXINFO:{
            auto& info=*reinterpret_cast<MINMAXINFO*>(lp);
            MONITORINFO mi{sizeof(mi)};
            if(GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&mi)){
                auto r=mi.rcWork;
                info.ptMaxPosition={r.left-mi.rcMonitor.left,r.top-mi.rcMonitor.top};
                info.ptMaxSize={r.right-r.left,r.bottom-r.top};
                info.ptMinTrackSize={min(info.ptMaxSize.x,LONG(660*scale)),min(info.ptMaxSize.y,LONG(480*scale))};
            }return 0;
        }
        case WM_NCHITTEST:{
            POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&pt);
            RECT rc{};GetClientRect(w,&rc);
            if(!IsZoomed(w)){
                const float edge=scale*6;
                bool l=pt.x<edge,r=pt.x>rc.right-edge,t=pt.y<edge,b=pt.y>rc.bottom-edge;
                if(t)return l?HTTOPLEFT:r?HTTOPRIGHT:HTTOP;
                if(b)return l?HTBOTTOMLEFT:r?HTBOTTOMRIGHT:HTBOTTOM;
                if(l||r)return l?HTLEFT:HTRIGHT;
            }
            if(pt.y<scale*60&&HitAt(pt.x/scale,pt.y/scale)<0)return HTCAPTION;
            return HTCLIENT;
        }
        case WM_DPICHANGED:{
            scale=HIWORD(wp)/96.f;auto& r=*reinterpret_cast<RECT*>(lp);
            SetWindowPos(w,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);return 0;
        }
        case WM_SIZE:Invalidate();return 0;
        case WM_ERASEBKGND:return 1;
        case WM_PRINTCLIENT:{
            RECT r{};GetClientRect(w,&r);Graphics graphics(reinterpret_cast<HDC>(wp));
            Paint(graphics,r.right/scale,r.bottom/scale);return 0;
        }
        case WM_PAINT:{
            PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);RECT rc{};GetClientRect(w,&rc);
            if(rc.right>0&&rc.bottom>0){
                auto mem=CreateCompatibleDC(dc);auto bmp=CreateCompatibleBitmap(dc,rc.right,rc.bottom);
                if(bmp&&mem){
                    auto old=SelectObject(mem,bmp);
                    {Graphics g(mem);Paint(g,rc.right/scale,rc.bottom/scale);}
                    BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY);
                    SelectObject(mem,old);
                }
                if(bmp)DeleteObject(bmp);
                if(mem)DeleteDC(mem);
            }
            EndPaint(w,&ps);return 0;
        }
        case WM_MOUSEMOVE:{
            if(!tracking){TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,w,0};tracking=TrackMouseEvent(&t)!=0;}
            int i=pos();if(i!=hover){hover=i;Invalidate();}return 0;
        }
        case WM_MOUSELEAVE:tracking=false;hover=-1;Invalidate();return 0;
        case WM_MOUSEWHEEL:Scroll(-GET_WHEEL_DELTA_WPARAM(wp)*78.f/WHEEL_DELTA);return 0;
        case WM_LBUTTONDOWN:key=-1;down=pos();if(down>=0)SetCapture(w);return 0;
        case WM_CAPTURECHANGED:down=-1;return 0;
        case WM_LBUTTONUP:{
            const int picked=down;down=-1;
            if(GetCapture()==w)ReleaseCapture();
            const int drop=pos();
            if(picked>=0&&picked==drop)Activate(picked);
            else if(picked>=0&&picked<int(hits.size())&&drop>=0&&hits[picked].strip>=0&&hits[picked].strip==hits[drop].strip){
                const auto action=screen.rows[hits[drop].strip].reorder;
                if(action){action(hits[picked].index,hits[drop].index);Load();}
            }
            return 0;
        }
        case WM_KEYDOWN:
            if(wp==VK_ESCAPE){DestroyWindow(w);return 0;}
            if(wp==VK_TAB&&!hits.empty()){
                const int n=static_cast<int>(hits.size());
                key=(key+(GetKeyState(VK_SHIFT)<0?-1:1)+n)%n;Invalidate();return 0;
            }
            if(wp==VK_RETURN||wp==VK_SPACE){Activate(key);return 0;}
            if(wp==VK_DOWN||wp==VK_NEXT||wp==VK_UP||wp==VK_PRIOR){
                Scroll((wp==VK_DOWN||wp==VK_NEXT?1.f:-1.f)*(wp==VK_NEXT||wp==VK_PRIOR?320.f:64.f));return 0;
            }
            if(wp==VK_F5){Load();return 0;}
            break;
        case RedrawData:if(!pending){pending=true;SetTimer(w,2,125,nullptr);}return 0;
        case WM_TIMER:if(wp==3){KillTimer(w,3);CompletePhoto();if(pendingPhoto.valid())SetTimer(w,3,32,nullptr);else Invalidate();return 0;}if(wp==2){KillTimer(w,2);Load();}return 0;
        case WM_DESTROY:
            Preview(L"");KillTimer(w,3);pendingName.clear();recent.clear();KillTimer(w,2);hwnd=nullptr;screen={};hits.clear();photos.clear();build={};
            hover=key=down=-1;pending=tracking=false;return 0;
        }
        return DefWindowProcW(w,msg,wp,lp);
    }
    static LRESULT CALLBACK Proc(HWND w,UINT m,WPARAM a,LPARAM b){
        if(m==WM_NCCREATE){
            auto self=static_cast<View*>(reinterpret_cast<CREATESTRUCTW*>(b)->lpCreateParams);
            self->hwnd=w;SetWindowLongPtrW(w,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        auto self=reinterpret_cast<View*>(GetWindowLongPtrW(w,GWLP_USERDATA));
        return self?self->Message(w,m,a,b):DefWindowProcW(w,m,a,b);
    }
    ~View(){if(hwnd)DestroyWindow(hwnd);pendingPhoto={};photos.clear();if(gdip)GdiplusShutdown(gdip);}
};
CoveManager::CoveManager():view_(std::make_unique<View>()){}
CoveManager::~CoveManager()=default;
HWND CoveManager::Handle()const{return view_->hwnd;}
Pane CoveManager::Current()const{return view_->page;}
void CoveManager::Refresh(){if(Handle())PostMessageW(Handle(),RedrawData,0,0);}
void CoveManager::Select(Pane p){if(Handle())view_->Go(p);}
void CoveManager::Close(){if(Handle())DestroyWindow(Handle());}
bool CoveManager::Show(HINSTANCE instance,Pane page,Builder build){
    auto& v=*view_;
    if(!v.hwnd){
        if(!v.gdip){GdiplusStartupInput init;if(GdiplusStartup(&v.gdip,&init,nullptr)!=Ok)return false;}
        WNDCLASSW wc{};wc.lpfnWndProc=View::Proc;wc.lpszClassName=WindowClass;wc.hInstance=instance;
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(IDI_LUME_APP));
        if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
        POINT cursor{};GetCursorPos(&cursor);MONITORINFO mi{sizeof(mi)};
        if(!GetMonitorInfoW(MonitorFromPoint(cursor,MONITOR_DEFAULTTOPRIMARY),&mi))return false;
        auto r=mi.rcWork;
        const DWORD style=WS_POPUP|WS_THICKFRAME|WS_SYSMENU|WS_MINIMIZEBOX|WS_MAXIMIZEBOX;
        if(!CreateWindowExW(WS_EX_APPWINDOW,WindowClass,L"泊岸桌面",style,r.left,r.top,600,470,nullptr,nullptr,instance,&v))return false;
        v.scale=GetDpiForWindow(v.hwnd)/96.f;
        int width=min(LONG(926*v.scale),r.right-r.left),height=min(LONG(686*v.scale),r.bottom-r.top);
        SetWindowPos(v.hwnd,nullptr,(r.left+r.right-width)/2,(r.top+r.bottom-height)/2,width,height,SWP_FRAMECHANGED|SWP_NOZORDER);
        DWORD corners=2;DwmSetWindowAttribute(v.hwnd,33,&corners,sizeof(corners));
    }
    v.build=std::move(build);v.Go(page);
    ShowWindow(v.hwnd,IsIconic(v.hwnd)?SW_RESTORE:SW_SHOW);
    SetForegroundWindow(v.hwnd);return true;
}
}
