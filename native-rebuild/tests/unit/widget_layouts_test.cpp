// Off-screen native layout regressions. Passing a directory exports the same
// frames as PNGs for visual review; no shell windows or live data are used.
#include "platform/windows/widget_ui/widget_scene.h"
#include "platform/windows/clock/clock_renderer.h"
#include "platform/windows/calendar/calendar_renderer.h"
#include "platform/windows/weather/weather_view.h"
#include "platform/windows/performance/performance_view.h"
#include "platform/windows/pomodoro/pomodoro_view.h"
#include "platform/windows/countdown/countdown_view.h"
#include "platform/windows/almanac/almanac_view.h"
#include "platform/windows/organizer/organizer_view.h"
#include "platform/windows/spectrum/spectrum_view.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <filesystem>
#include <cmath>
#include <cstdio>
#include <cstdlib>
using namespace lume;
using namespace lume::platform::windows;
using Microsoft::WRL::ComPtr;
namespace {
void Check(bool ok,const char* reason){
    if(!ok){std::fprintf(stderr,"%s\\n",reason);std::exit(1);}
}
void Write(const std::filesystem::path& path,unsigned sheetWidth,unsigned sheetHeight,std::vector<uint32_t> sheet){
    for(auto& pixel:sheet){
        const auto a=pixel>>24;
        if(!a||a==255)continue;
        const auto straight=[&](unsigned shift){return std::min(255u,((pixel>>shift)&255)*255/a)<<shift;};
        pixel=(a<<24)|straight(16)|straight(8)|straight(0);
    }
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) || FAILED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
        FAILED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) ||
        FAILED(frame->SetSize(sheetWidth, sheetHeight)) || FAILED(frame->SetPixelFormat(&format)) ||
        FAILED(frame->WritePixels(sheetHeight, sheetWidth * 4, static_cast<UINT>(sheet.size() * 4),
            reinterpret_cast<BYTE*>(sheet.data()))) || FAILED(frame->Commit()) || FAILED(encoder->Commit())) std::exit(6);
}
void Run(const std::filesystem::path& output){
    namespace scope=glass_scope;
    namespace scene=widget_scene;
    scene::Set(0,scene::Sunset);
    ClockRenderer clockRenderer;
    CalendarRenderer calendarRenderer;
    WidgetCanvas canvas;
    constexpr float w=400,h=190;
    constexpr unsigned dpi=144;
    const SYSTEMTIME stamp{2026,12,2,29,10,8,36,0};
    const calendar::Date date{2026,12,29};
    WeatherReading reading;auto& data=reading.snapshot.emplace();
    data.cityName=u8"杭州";data.condition=u8"晴";data.temperature=24;data.humidity=68;data.weatherCode=0;
    data.apparentTemperature=25;
    data.forecast.push_back({"2026-12-29",27,16,0,u8"晴"});
    const double curve[]={24,25,27,26,24,22};
    for(int i=0;i<6;++i)data.hourly.push_back({"2026-12-29T"+std::to_string(10+i)+":00",curve[i],i<2?0:i<4?2:3,"",true});
    for(const auto& item:scene::Components){
        std::vector<uint32_t> previous;
        for(int face=1;face<=scene::LayoutLimit(item.scope);++face){
            scene::SetLayout(item.scope,face);
            Check(scene::Layout(item.scope)==face&&scene::Resolve(item.scope)==scene::Sunset,"independent artwork");
            const auto capture=[&](const auto& image,const std::string& suffix=""){
                Check(!image.pixels.empty()&&image.width*image.height==image.pixels.size(),"image size");
                if(suffix.empty()){
                    Check(image.pixels!=previous,"different render for each layout");
                    previous=image.pixels;
                }
                if(!output.empty())Write(output/(std::string(item.key)+std::to_string(face)+suffix+".png"),
                    image.width,image.height,image.pixels);
            };
            if(item.scope==scope::Clock){
                ClockBitmap result;
                for(const auto style:{clock::Style::Simple,clock::Style::DigitalCard}){
                    auto look=clock::DefaultProfiles()[clock::Index(style)];
                    look.scale=100;look.legacySize=false;
                    Check(clockRenderer.Render(style,look,stamp,dpi,result),"render clock");
                    capture(result,clock::IsCard(style)?"-square":"");
                }
                continue;
            }
            if(item.scope==scope::Calendar){
                for(const auto theme:{calendar::Theme::Spacious,calendar::Theme::Grid,calendar::Theme::Island}){
                    calendar::Preferences prefs;prefs.theme=theme;
                    const calendar::CalendarModel model(date,theme);
                    CalendarBitmap bitmap;CalendarLayout layout;
                    Check(calendarRenderer.Render(prefs,model,dpi,bitmap,{},&layout),"render calendar");
                    for(int i=0;i<42;++i)if(model.Grid()[i].currentMonth){
                        const auto r=layout.cells[i];
                        const auto hit=layout.HitTest(r.x+r.width/2,r.y+r.height/2);
                        Check(r.width>0&&r.height>0&&hit.kind==CalendarHitKind::Day&&hit.day==i,"calendar hit matches day");
                    }
                    capture(bitmap,theme==calendar::Theme::Grid?"-square":theme==calendar::Theme::Island?"-island":"");
                }
                continue;
            }
            Check(canvas.Begin(w,h,dpi),"begin render");WidgetBitmap bitmap;
            if(item.scope!=scene::Spectrum)canvas.Scene({0,0,w,h},22,item.scope);
            Check(item.scope==scene::Spectrum||canvas.Layout()==face,"instance layout on canvas");
            switch(item.scope){
            case scope::Weather:{
                DrawWeather(canvas,w,h,reading,"auto");
                const auto boxes=WeatherTipRects(w,h,face+4);
                Check(boxes[0].width>0&&((boxes[2].width>0)==(face!=3)),"forecast hover regions");
                break;}
            case scope::Almanac:{
                AlmanacView view;view.SetDate(date);view.Draw(canvas,w,h);
                const auto panels=view.Panels(w,h);
                Check(panels.size()==2&&panels[0].width>0&&panels[1].height>0,"activity panels");
                break;}
            case scope::Performance:{
                performance::Snapshot s;s.cpu=62;s.gpu=28;s.memory=71;s.download=1544000;s.upload=94000;
                s.usedMemory=12000000000;s.totalMemory=17000000000;
                DrawPerformance(canvas,w,h,s,false);break;}
            case scope::Pomodoro:{
                pomodoro::Snapshot timer;timer.remaining=1120000;timer.length=1500000;timer.round=2;timer.rounds=4;
                DrawPomodoro(canvas,w,h,timer,{});break;}
            case scope::Countdown:{
                countdown::Reading r;r.title=u8"新年旅行";r.target={2027,1,5};r.set=true;r.days=7;
                DrawCountdown(canvas,w,h,r,{});break;}
            case scope::Organizer:{
                organizer::Collection c;c.title=u8"项目文件";
                for(auto name:{u8"草稿",u8"旅行",u8"备忘",u8"灵感",u8"照片",u8"日程"})c.items.push_back({name,name,name});
                OrganizerViewState view;view.face=face;
                DrawOrganizer(canvas,w,h,c,{}, {},view);
                const auto layout=LayoutOrganizer(w,h,c,view);
                Check(layout.list==(face==2)&&layout.cells.size()==6,"organizer layout");
                const auto first=layout.cells[0].bounds;
                const auto hit=HitOrganizer(w,h,c,first.x+first.width/2,first.y+first.height/2,view);
                Check(hit.kind==OrganizerHit::Kind::Item&&hit.index==0,"organizer hit matches first item");
                break;}
            case scene::Spectrum:{
                std::vector<float> sample(40);
                for(int i=0;i<40;++i)sample[i]=.15f+.72f*std::abs(std::sin(i*.43f));
                DrawSpectrumTrace(canvas,w,h,sample,{},spectrum::Style::Waves,scene::Sunset,face);break;}
            default:Check(canvas.Finish(bitmap),"finish session-owned panel");continue;
            }
            Check(canvas.Finish(bitmap),"finish render");capture(bitmap);
        }
        scene::SetLayout(item.scope,0);
    }
    scene::Set(0,0);
}
}
int wmain(int argc,wchar_t** argv){
    Check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)),"COM");
    Run(argc>1?std::filesystem::path(argv[1]):std::filesystem::path());
    CoUninitialize();
    return 0;
}
