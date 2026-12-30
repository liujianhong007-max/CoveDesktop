#include "apps/shell/token_garden.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace lume::shell {
namespace {
using namespace platform::windows;
using Align=WidgetTextAlign;
constexpr unsigned Cream=0xfff2cd,Mint=0xa0efbd;
std::wstring Fmt(long long n,bool full=false){
    if(n<0)return n==-1?L"未检测到":L"暂不可用";
    if(full||n<1000){
        auto s=std::to_wstring(n);
        for(int i=static_cast<int>(s.size())-3;i>0;i-=3)s.insert(static_cast<size_t>(i),L",");
        return s;
    }
    const double a=static_cast<double>(n);
    wchar_t b[40]{};
    swprintf_s(b,L"%.2f%s",a>=1e9?a/1e9:a>=1e6?a/1e6:a/1000.,a>=1e9?L"B":a>=1e6?L"M":L"K");
    return b;
}
void Star(WidgetCanvas& c,float x,float y,float s,unsigned color){
    c.Polygon({x-s,y,x-.18f*s,y-.2f*s,x,y-s*1.45f,x+.18f*s,y-.2f*s,x+s,y,x+.2f*s,y+.2f*s,x,y+s*1.45f,x-.2f*s,y+.2f*s},color);
}
void Flower(WidgetCanvas& c,float x,float base,float h,float size,unsigned shade,int i,float stage){
    const float lean=i%2==0?-5.f:5.f;
    const float y=base-(.18f+.82f*stage)*h;
    c.Polyline({x,base,x-lean*.5f,(y+base)*.5f,x+lean,y},0x8dd39a,.96f,2.1f);
    for(int k=0;k<2;++k){
        const float s=k?1.f:-1.f;
        const float ly=base-(base-y)*(k?.25f:.46f);
        const float dx=s*(7+stage*6);
        c.Polygon({x-lean*.24f,ly,x+dx*.4f,ly-7,x+dx,ly-8,x+dx*.75f,ly-2,x+dx*.42f,ly+1},k?0x66be85:0xafd87a,.97f,1);
    }
    if(stage<.04f)return;
    const float cx=x+lean;
    if(stage<.99f){
        c.Ellipse({cx-4,y-6,8,12},shade,.95f);c.Polygon({cx-6,y,cx,y+7,cx+6,y+1,cx,y+3},0x6bbb70);return;
    }
    c.Ellipse({cx-size*1.3f,y-size*1.3f,size*2.6f,size*2.6f},shade,.08f);
    const int petals=i%3==1?8:6;
    for(int j=0;j<petals;++j){
        const float a=static_cast<float>(j)*6.283185f/static_cast<float>(petals);
        const float r=size*.4f;
        c.Ellipse({cx+size*.55f*std::cos(a)-r,y+size*.55f*std::sin(a)-r,r*2,r*2},shade);
    }
    c.Ellipse({cx-size*.37f,y-size*.37f,size*.74f,size*.74f},0xd97737);
    c.Ellipse({cx-size*.32f,y-size*.35f,size*.60f,size*.59f},0xffdd69);
}
}
void DrawGarden(WidgetCanvas& c,float w,float h,const GardenStats& data,bool details){
    const float z=std::min(w/600.f,h/192.f);
    const float extra=w/z-600.f;
    c.Rounded({0,0,w,h},21,0x102c30);
    c.OutlineRounded({.8f,.8f,w-1.6f,h-1.6f},20,0xb7fbdc,1,.26f);
    c.Offset(0,(h-192*z)*.5f);c.Scale(z);
    const float right=600+extra;
    long long sum=0;
    for(auto n:data.values)if(n>0)sum+=n;
    const long long blooms=sum/1000000;
    const float fraction=static_cast<float>(sum%1000000)/1000000.f;
    const bool ready=data.date>0;
    c.Rounded({15,19,4,18},2,Mint);
    c.Text(L"Token 花园",{27,13,139,28},17,Cream,1,true);
    c.Text(data.stale?L"待刷新":L"今日",{143,17,62,22},12,data.stale?0xffb78e:Mint,.96f);
    auto figure=!ready?(data.stale?L"未连接":L"读取中"):Fmt(sum,details);
    const float font=std::min(41.f,171.f*36.f/std::max(1.f,c.MeasureText(figure,36,true)));
    c.Text(figure,{18,43,179,52},font,0xffffff,1,true);
    c.Text(ready?L"已开 "+std::to_wstring(blooms)+L" 朵  ·  "+std::to_wstring((sum%1000000)/10000)+L"%":L"等待本机用量",{20,94,172,23},14,0xc4e4d1,.96f);
    c.Rounded({20,122,158,5},2.5f,0x42706b,.69f);
    if(fraction>.002f)c.Rounded({20,122,158*fraction,5},2.5f,Mint);
    c.Rounded({18,141,158,33},16.5f,0x2c514c);
    c.Text(details?L"返回花园   ‹":L"用量明细   ›",{18,141,158,33},14,Mint,1,true,Align::Center);
    if(details){
        c.Line(195,22,195,170,0xffffff,.16f);
        constexpr const wchar_t* names[]={L"Codex",L"Claude Code",L"OpenCode",L"WorkBuddy",L"Hermes",L"DeepSeek",L"Gemini CLI"};
        const float cw=(right-228)*.5f;
        for(int i=0;i<7;++i){
            const auto n=data.values[static_cast<size_t>(i)];
            const float x=210+cw*static_cast<float>(i/4),y=17.f+static_cast<float>(i%4)*32;
            c.Text(names[i],{x,y,99,26},13,0xe4eee2,1,true);
            const auto value=ready?Fmt(n):L"—";
            c.Text(value,{x+88,y,cw-96,26},13,n>0?Mint:0xafc4c0,1,false,Align::Right);
        }
        c.Text(L"本机今日用量   ·   每 100 万 token 开一朵花",{211,151,right-218,24},13,0xa8ccba);
    }else{
        const float span=right-208;
        const float moon=right-82;
        c.Rounded({196,10,span,172},16,0x21435a);
        c.Rounded({196,44,span,138},16,0x285269);
        c.Rounded({196,69,span,113},16,0x346a79);
        for(int i=0;i<38;++i){
            const float x=212+std::fmod(static_cast<float>(i*73),span-34);
            const float y=20+static_cast<float>(i*29%65);
            if(i%7==0)Star(c,x,y,2.8f,Cream);else c.Ellipse({x,y,2,2},0xffefbe,.68f);
        }
        for(int i=4;i>=1;--i){float r=14.f+static_cast<float>(i)*6;c.Ellipse({moon-r,49-r,2*r,2*r},0xfde39b,.06f);}
        c.Ellipse({moon-17,32,34,34},0xffedb1);
        c.Ellipse({moon-8,29,28,28},0x37586b);
        c.Polygon({196,92,244,65,305,99,366,57,402,88,451,72,right-60,99,right-12,72,right-12,139,196,139},0x2a5967);
        c.Polygon({196,108,260,94,309,104,387,80,421,103,right-85,83,right-12,111,right-12,142,196,142},0x204d53);
        for(int i=0;i<16;++i){
            const float x=207+static_cast<float>(i)*(span-22)/15.f;
            const float t=static_cast<float>(i*23%27)+19;
            for(float r:{0.f,8.f,16.f})c.Polygon({x-10,114+r,x,114+r-t*.72f,x+10,114+r},0x174342,.90f);
        }
        c.Rounded({196,118,span,64},16,0x184938);
        for(int i=0;i<14;++i){
            const float x=213.f+static_cast<float>(i)*(span-35)/13;
            c.Ellipse({x-16,114+static_cast<float>(i*7%11),32,28},i%3==0?0x31715a:0x205b49);
        }
        const unsigned colors[]={0xffaf8c,0xf9e08b,0xfff5de,0xe3b6ff,0xff8dae,0x99ddf3};
        const int done=static_cast<int>(std::min(10LL,blooms));
        const int focus=static_cast<int>(blooms%10);
        for(int i=0;i<10;++i){
            const float x=303+(span-125)*static_cast<float>(i)/9;
            const float length=39+static_cast<float>(i*37%45);
            const float pos=148+static_cast<float>(i*13%12);
            const bool next=i==focus&&done<10;
            const float stage=i<done?1.f:next?fraction:0.f;
            Flower(c,x,pos,length,i%2?10.5f:12.5f,colors[(i+static_cast<int>((blooms/10)%6))%6],i,stage);
        }
        for(int i=0;i<26;++i){
            const float x=207+(span-23)*static_cast<float>(i)/25.f;
            const float y=162+static_cast<float>(i*17%12);
            c.Polygon({x-4,y,x-7,y-9,x,y-3,x+6,y-13,x+5,y},i%3==0?0x6fb36e:0x42895e);
            if(i%3==1)c.Ellipse({x+1,y-8,3.5f,3.5f},0xffdd82);
        }
        c.Ellipse({208,149,78,12},0x0c2721,.55f);
        c.ImageResource(5897,{199,73,93,85});
        c.Rounded({210,22,138,24},12,0x0e2c39,.79f);
        c.Text(L"100 万 token / 朵",{210,22,138,24},12,0xffefc9,.97f,true,Align::Center);
        if(done==10)Star(c,303+(span-125)*static_cast<float>(focus)/9,65,5+fraction*3,0xffef9e);
    }
    c.Scale(1);c.Offset(0,0);
}
} // namespace lume::shell
