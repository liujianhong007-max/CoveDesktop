#pragma once
#include "platform/windows/widget_ui/widget_scene.h"
#include <d2d1.h>
#include <cmath>
#include <initializer_list>

// Vector scenes are drawn on the existing D2D target, behind live content.
// The thumbnail generator uses the same paths. No image decode, timer or
// retained per-widget bitmap is needed.
namespace lume::platform::windows::widget_scene {
namespace art {
using Point=D2D1_POINT_2F;
using Bounds=D2D1_RECT_F;
using Ink=uint32_t;
template<class T> struct Local {
    T* p=nullptr;
    Local()=default;
    Local(const Local&)=delete;
    Local& operator=(const Local&)=delete;
    ~Local(){if(p)p->Release();}
    T* operator->()const{return p;}
};
struct Painter {
    ID2D1RenderTarget* target;
    ID2D1Factory* factory;
    ID2D1SolidColorBrush* brush;
    float w,h,u;
    unsigned seed=4709;
    float Noise(){
        seed=seed*1664525u+1013904223u;
        return static_cast<float>((seed>>8)&65535u)/65535.f;
    }
    void Line(float x,float y,float right,float bottom,Ink ink,float alpha,float width=1) {
        brush->SetColor(D2D1::ColorF(ink,alpha));
        target->DrawLine({x,y},{right,bottom},brush,width);
    }
    void Disk(float x,float y,float radius,Ink ink,float alpha,float stroke=0) {
        brush->SetColor(D2D1::ColorF(ink,alpha));
        const auto circle=D2D1::Ellipse({x,y},radius,radius);
        if(stroke>0)target->DrawEllipse(circle,brush,stroke);
        else target->FillEllipse(circle,brush);
    }
    void Shape(const Point* points,unsigned count,Ink ink,float alpha,float stroke=0) {
        Local<ID2D1PathGeometry> path;
        Local<ID2D1GeometrySink> sink;
        if(FAILED(factory->CreatePathGeometry(&path.p))||FAILED(path->Open(&sink.p)))return;
        sink->BeginFigure(points[0],stroke?D2D1_FIGURE_BEGIN_HOLLOW:D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLines(points+1,count-1);
        sink->EndFigure(stroke?D2D1_FIGURE_END_OPEN:D2D1_FIGURE_END_CLOSED);
        if(FAILED(sink->Close()))return;
        brush->SetColor(D2D1::ColorF(ink,alpha));
        if(stroke)target->DrawGeometry(path.p,brush,stroke);
        else target->FillGeometry(path.p,brush);
    }
    void Path(std::initializer_list<Point> points,Ink ink,float alpha,float stroke=0) {
        Shape(points.begin(),static_cast<unsigned>(points.size()),ink,alpha,stroke);
    }
    void Wash(Point from,Point to,Ink a,Ink b,Ink c,float start,float middle,float end,float stop=.5f) {
        D2D1_GRADIENT_STOP colors[]={{0,D2D1::ColorF(a,start)},{stop,D2D1::ColorF(b,middle)},{1,D2D1::ColorF(c,end)}};
        Local<ID2D1GradientStopCollection> palette;
        Local<ID2D1LinearGradientBrush> gradient;
        if(FAILED(target->CreateGradientStopCollection(colors,3,&palette.p))||
            FAILED(target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(from,to),palette.p,&gradient.p)))return;
        target->FillRectangle({0,0,w,h},gradient.p);
    }
    void Halo(float x,float y,float radius,Ink a,Ink b,float alpha) {
        D2D1_GRADIENT_STOP colors[]={{0,D2D1::ColorF(a,alpha)},{.45f,D2D1::ColorF(b,alpha*.57f)},{1,D2D1::ColorF(b,0.f)}};
        Local<ID2D1GradientStopCollection> palette;
        Local<ID2D1RadialGradientBrush> gradient;
        if(FAILED(target->CreateGradientStopCollection(colors,3,&palette.p))||
            FAILED(target->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({x,y},{0,0},radius,radius),palette.p,&gradient.p)))return;
        target->FillRectangle({0,0,w,h},gradient.p);
    }
    void Star(float x,float y,float size,Ink ink,float alpha){
        Path({{x-size,y},{x-size*.18f,y-size*.16f},{x,y-size*1.3f},{x+size*.18f,y-size*.16f},
              {x+size,y},{x+size*.18f,y+size*.16f},{x,y+size*1.3f},{x-size*.18f,y+size*.16f}},ink,alpha);
    }
    void Ridge(float base,float depth,float offset,Ink ink,float alpha) {
        Point points[100]{};
        for(unsigned i=0;i<=96;++i) {
            const float t=i/96.f, f=t*11+offset;
            const float v=.46f*std::sin(f)+.19f*std::sin(2.7f*f)+.12f*std::cos(4.8f*f)+.13f*(Noise()-.5f);
            points[i]={w*t,h*base+u*depth*v};
        }
        points[97]={w,h};points[98]={0,h};
        Shape(points,99,ink,alpha);
    }
    void Pine(float x,float y,float size,Ink ink) {
        Line(x,y,x,y-size,ink,.95f,size*.039f);
        for(int i=0;i<5;++i){
            const float top=y-size+size*.135f*i,span=size*(.07f+i*.028f);
            Path({{x,top},{x-span,top+size*.28f},{x,top+size*.22f},{x+span,top+size*.28f}},ink,.96f);
        }
    }
    void Mountain(float x,float y){
        Wash({0,0},{0,h},0x0b3442,0x508783,0x183c43,.87f,.88f,.92f,.58f);
        Halo(x,y,u*.62f,0xffedbd,0x97d5bd,.61f);
        Disk(x,y,u*.113f,0xffdfa0,.98f);
        Disk(x,y,u*.134f,0xffebbe,.65f,.6f);
        for(int i=0;i<10;++i){
            const float a=Noise()*w,b=(.24f+.26f*Noise())*h;
            Line(a,b,a+u*(.11f+Noise()*.45f),b,0xfff3cd,.24f,Noise()*1.2f+.35f);
        }
        Ridge(.56f,.225f,3.1f,0x3d7270,.89f);
        Ridge(.66f,.25f,5.6f,0x164b52,.93f);
        Wash({0,h*.54f},{0,h*.85f},0xa1ddd1,0xa1ddd1,0x80ccbf,0,.23f,.39f);
        Ridge(.81f,.22f,.13f,0x0e3941,1);
        Ridge(.95f,.19f,4.51f,0x082b33,1);
        for(int i=0;i<13;++i) {
            const float f=Noise();
            Pine(w-u*.47f*f,h*(.89f+f*.11f),u*(.10f+.21f*(1-f)*Noise()),0x072b30);
        }
        for(int i=0;i<3;++i) {
            const float bx=x-u*(.21f+.065f*i),by=y+u*(i==1?-.054f:i==2?-.03f:.012f);
            const float q=u*(.034f-.005f*i);
            Path({{bx-q,by-q*.5f},{bx-q*.4f,by-q*.39f},{bx,by},{bx+q*.36f,by-q*.56f},{bx+q,by-q*.84f}},
                0x092f37,.9f,std::max(.65f,q*.21f));
        }
    }
    void Palm(float x,float y,float s) {
        const auto ink=0x251a3cu;
        Path({{x+s*.1f,y+s},{x+s*.17f,y+s},{x+s*.14f,y+s*.51f},{x,y},{x+s*.083f,y+s*.54f}},ink,1);
        for(int j=0;j<7;++j){
            const float a=j*.90f+.35f;
            const float dx=std::cos(a)*s*.44f,dy=std::sin(a)*s*.30f;
            Path({{x,y},{x+dx*.33f,y+dy*.34f-s*.075f},{x+dx*.65f,y+dy*.64f-s*.06f},{x+dx,y+dy+s*.046f},
                {x+dx*.61f,y+dy*.71f},{x+dx*.65f,y+dy*.78f+s*.045f},{x+dx*.24f,y+dy*.35f}},ink,.97f);
        }
    }
    void Coast(float x,float y){
        Wash({0,0},{0,h},0x48205e,0xe66c73,0xffc374,.93f,.94f,.99f,.50f);
        Halo(x,y,u*.52f,0xffdd93,0xff7d6d,.93f);
        const float r=.183f*u;
        Disk(x,y,r,0xffe8a4,1);
        for(int i=0;i<8;++i){
            const float f=-.02f+i*.135f;
            const float dx=r*std::sqrt(1-f*f);
            Line(x-dx,y+r*f,x+dx,y+r*f,0xff896c,.91f,r*(.018f+i*.011f));
        }
        for(int i=0;i<10;++i){
            const float a=w*Noise(),b=(.12f+.39f*Noise())*h;
            Line(a,b,a+(.1f+.42f*Noise())*u,b,0xffc99b,.23f,.55f+Noise()*1.3f);
        }
        const float sea=h*.61f;
        target->PushAxisAlignedClip({0,sea,w,h},D2D1_ANTIALIAS_MODE_ALIASED);
        Wash({0,sea},{0,h},0xaf536c,0x604575,0x262552,1,1,1);
        for(int i=0;i<65;++i){
            const float t=Noise(),a=i%3==0?w*Noise():x+(Noise()-.5f)*(t+.3f)*u*.57f;
            const float b=sea+t*(h-sea);
            Line(a,b,a+(.014f+Noise()*.105f)*u,b,0xffc689,i%3==0?.21f:.88f-t*.62f,.6f+Noise()*1.45f);
        }
        target->PopAxisAlignedClip();
        Path({{0,h*.44f},{.19f*w,h*.59f},{.27f*w,h*.54f},{.42f*w,h*.64f},{.56f*w,h*.67f},{0,h*.67f}},0x6a3f6b,.97f);
        Path({{w,h*.57f},{w-u*.10f,h*.63f},{w-u*.21f,h*.72f},{w-u*.29f,h*.88f},{w-u*.68f,h},{w,h}},0x251a3c,1);
        Palm(w-u*.135f,h*.33f,.44f*u);
        Palm(w-u*.235f,h*.51f,.31f*u);
        for(int i=0;i<10;++i)Disk(w*Noise(),h*Noise()*.26f,Noise()*.69f+.35f,0xffedce,.67f);
    }
    void Space(float x,float y){
        Wash({0,0},{w,h},0x080f2d,0x212353,0x112244,.96f,.93f,.92f,.64f);
        Halo(w*.92f,h*.1f,u*.84f,0x643fac,0x5445ab,.82f);
        for(int i=0;i<66;++i){
            const float sx=w*Noise(),sy=h*Noise(),r=.27f+Noise()*.87f;
            Disk(sx,sy,r,0xe2edff,Noise()*.65f+.22f);
        }
        const float r=u*.139f;
        Disk(x,y,2.05f*r,0xadbffa,.33f,.65f);
        Disk(x,y,2.56f*r,0xadbffa,.24f,.6f);
        Disk(x-r*2.04f,y-r*1.54f,r*.134f,0x77e6ff,.95f);
        Halo(x,y,r*2.4f,0x99aeff,0x654def,.57f);
        Disk(x,y,r,0x827bff,1);
        for(int i=1;i<=8;++i){
            const float f=i/8.f;
            Disk(x-r*f*.39f,y-r*f*.36f,r*(1-f*.55f),Mix(0x9180ff,0x99eaff,f),.52f);
        }
        Disk(x,y,r,0xcfebff,.8f,.75f);
        Point ring[66]{};
        for(int i=0;i<=64;++i) {
            const float angle=-.99f+i*.081f;
            const float dx=r*1.86f*std::cos(angle),dy=r*.39f*std::sin(angle);
            ring[i]={x+dx*.93f+dy*.37f,y-dx*.37f+dy*.93f};
        }
        Shape(ring,65,0xa3b0ff,.40f,r*.17f);
        Shape(ring,65,0xe9efff,.9f,r*.053f);
        for(int i=0;i<5;++i)Star(Noise()*w,Noise()*h,u*(.011f+Noise()*.016f),0xf8f4ff,.89f);
        Point group[]={{w*.046f,h*.30f},{w*.13f,h*.175f},{w*.21f,h*.245f},{w*.27f,h*.12f},{w*.32f,h*.18f}};
        Shape(group,5,0x80cfff,.61f,.83f);
        for(const auto& p:group)Disk(p.x,p.y,u*.009f,0xb0e6ff,.92f);
    }
    void Details(uint32_t kind,Ink ink,float x,float y){
        if(kind==glass_scope::Music||kind==glass_scope::Clock||kind==glass_scope::Pomodoro){
            if(kind==glass_scope::Music)for(int i=0;i<5;++i)Disk(x,y,u*(.21f+.025f*i),ink,.27f,.6f);
            else for(int i=0;i<48;++i){
                const float a=i*.1308997f,cs=std::cos(a)*u,sn=std::sin(a)*u;
                const float b=i%4?.226f:.245f;
                Line(x+.209f*cs,y+.209f*sn,x+b*cs,y+b*sn,ink,i%4?.37f:.71f,.9f);
            }
        } else if(kind==glass_scope::Performance){
            for(float x0=0;x0<w;x0+=std::max(16.f,u*.12f))Line(x0,0,x0,h,ink,.12f,.65f);
            for(float y0=0;y0<h;y0+=std::max(16.f,u*.12f))Line(0,y0,w,y0,ink,.12f,.65f);
        } else if(kind==glass_scope::Almanac){
            const float s=.09f*u;
            brush->SetColor(D2D1::ColorF(0xf45443u,.74f));
            target->DrawRoundedRectangle(D2D1::RoundedRect({w-s-14,h-s-13,w-14,h-13},2,2),brush,1.4f);
            for(int i=1;i<=3;++i)Line(w-s-14+s*i/4,h-s-10,w-s-14+s*i/4,h-16,0xff785b,.83f,1.45f);
        } else if(kind==glass_scope::Countdown) {
            for(int i=0;i<9;++i)Disk(w/2+(i-4)*u*.063f,h-u*.075f,i==4?2.2f:1.25f,ink,i==4?.95f:.46f);
        } else if(kind==glass_scope::Weather){
            for(int i=0;i<3;++i){
                const float top=y+u*(.08f+.029f*i);
                Line(x-u*(.19f+i*.048f),top,x+u*(.06f+i*.063f),top,ink,.5f,.9f);
            }
        }
    }
};
inline void Frame(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush,Bounds b,float radius,int scene,bool photo){
    const auto ink=scene==Mist?0xf9df9au:scene==Sunset?0xffc39cu:0x98deffu;
    const float side=std::min(b.bottom-b.top,b.right-b.left);
    const float inset=std::min(side*.08f,photo?5.f:scene==Mist?4.f:1.f);
    brush->SetColor(D2D1::ColorF(ink,photo?.95f:.42f));
    const float r=std::max(0.f,radius-inset);
    const auto border=D2D1::RoundedRect({b.left+inset,b.top+inset,b.right-inset,b.bottom-inset},r,r);
    target->DrawRoundedRectangle(border,brush,photo?2.6f:.78f);
    if(photo&&side>48){
        if(scene==Sunset){
            for(float at=b.left+radius+7;at+5<b.right-radius-4;at+=14)
                for(const float y:{b.top+7,b.bottom-11})target->FillRoundedRectangle(D2D1::RoundedRect({at,y,at+6,y+4},1,1),brush);
        } else if(scene==Orbit){
            for(const float x:{b.left+13,b.right-13})for(const float y:{b.top+radius+5,b.bottom-radius-5}){
                target->DrawLine({x-4,y},{x+4,y},brush,1.25f);target->DrawLine({x,y-4},{x,y+4},brush,1.25f);
            }
        } else {
            target->DrawRoundedRectangle(D2D1::RoundedRect({b.left+9,b.top+9,b.right-9,b.bottom-9},std::max(0.f,r-4),std::max(0.f,r-4)),brush,.85f);
        }
    }
}
} // namespace art
inline void PaintScene(ID2D1RenderTarget* target,D2D1_RECT_F box,float radius,int scene,uint32_t kind,
                       bool darkInk=false,bool preview=false,bool photo=false,bool overlayText=false){
    const float w=box.right-box.left,h=box.bottom-box.top;
    if(!scene||!target||w<12||h<12)return;
    radius=std::clamp(radius,0.f,std::min(w,h)*.5f);
    art::Local<ID2D1SolidColorBrush> brush;
    if(FAILED(target->CreateSolidColorBrush(D2D1::ColorF(0xffffffu),&brush.p)))return;
    if(photo){art::Frame(target,brush.p,box,radius,scene,true);return;}
    art::Local<ID2D1Factory> factory;
    target->GetFactory(&factory.p);
    art::Local<ID2D1RoundedRectangleGeometry> clip;
    art::Local<ID2D1Layer> layer;
    if(!factory.p||FAILED(factory->CreateRoundedRectangleGeometry(D2D1::RoundedRect({0,0,w,h},radius,radius),&clip.p))||
       FAILED(target->CreateLayer(nullptr,&layer.p)))return;
    D2D1_MATRIX_3X2_F old{};
    target->GetTransform(&old);
    target->SetTransform(D2D1::Matrix3x2F::Translation(box.left,box.top)*old);
    const bool dense=kind==glass_scope::Organizer||kind==glass_scope::Calendar||kind==glass_scope::TodayTodo;
    target->PushLayer(D2D1::LayerParameters({0,0,w,h},clip.p,D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                         D2D1::IdentityMatrix(),preview?1.f:dense?.79f:.86f),layer.p);
    const float u=std::min(w*.82f,h);
    art::Painter p{target,factory.p,brush.p,w,h,u};
    const float x=w-(scene==Sunset?.45f:.36f)*u,y=h*(scene==Sunset?.43f:scene==Orbit?.32f:.28f);
    if(scene==Mist)p.Mountain(x,y);
    else if(scene==Sunset)p.Coast(x,y);
    else p.Space(x,y);
    const auto tint=scene==Mist?0xffdc97u:scene==Sunset?0xffc895u:0xa5f3ffu;
    if(!preview){
        p.Details(kind,tint,x,y);
        const auto depth=scene==Mist?0x06272du:scene==Sunset?0x2b153au:0x060e2eu;
        if(darkInk)p.Wash({0,0},{w,0},0xfffbeb,0xfffaf0,0xfff9e9,.86f,.82f,.57f);
        else if(overlayText)p.Wash({0,0},{w,h*.23f},depth,depth,depth,dense?.72f:.54f,dense?.65f:.53f,dense?.59f:.48f);
        else p.Wash({0,0},{w,h*.23f},depth,depth,depth,dense?.72f:.54f,dense?.59f:.44f,dense?.39f:.09f);
    }
    target->PopLayer();
    target->SetTransform(&old);
    if(!preview)art::Frame(target,brush.p,box,radius,scene,false);
}
} // namespace lume::platform::windows::widget_scene
