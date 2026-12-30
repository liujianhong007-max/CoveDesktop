#pragma once
#include "core/wallpaper/cove_scene.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <wrl/client.h>
#include <string>

namespace lume::platform::windows::live {
using Microsoft::WRL::ComPtr;
inline constexpr wchar_t Property[]=L"Cove.Wallpaper.Scene";
inline constexpr UINT_PTR Timer=43198;
struct Scene {
    int mode=0,width=0,height=0;
    bool playing=false;
    double phase=0,x=.5,y=.5,energy=0;
    ULONGLONG last=0,refresh=0;
    std::vector<unsigned> pixels;
    ComPtr<IAudioMeterInformation> meter;

    // Read only the output device peak, never samples or the microphone.
    void Level(ULONGLONG now){
        if(mode!=3)return;
        if(now>=refresh){
            refresh=now+10000;
            meter.Reset();
            ComPtr<IMMDeviceEnumerator> devices;
            ComPtr<IMMDevice> device;
            if(SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&devices)))&&
               SUCCEEDED(devices->GetDefaultAudioEndpoint(eRender,eMultimedia,&device)))
                device->Activate(__uuidof(IAudioMeterInformation),CLSCTX_INPROC_SERVER,nullptr,reinterpret_cast<void**>(meter.GetAddressOf()));
        }
        float amplitude=0;
        if(meter && FAILED(meter->GetPeakValue(&amplitude)))meter.Reset();
        energy+=(std::sqrt(std::clamp(double(amplitude),0.,1.))-energy)*.23;
    }
    void Frame(HWND host,const RECT& r){
        const int w=r.right,h=r.bottom;
        if(w<1||h<1)return;
        const auto now=GetTickCount64();
        phase=std::fmod(phase+std::min(100.,double(now-last))*.00024,lume::wallpaper::scene::Tau);
        last=now;
        POINT mouse{};
        if(GetCursorPos(&mouse)&&ScreenToClient(host,&mouse)){
            x+=(std::clamp(double(mouse.x)/w,0.,1.)-x)*.07;
            y+=(std::clamp(double(mouse.y)/h,0.,1.)-y)*.07;
        }
        Level(now);
        SYSTEMTIME clock{};GetLocalTime(&clock);
        const double scale=std::min({1.,1280./w,900./h});
        width=std::max(64,int(w*scale));height=std::max(64,int(h*scale));
        pixels.resize(size_t(width)*height);
        lume::wallpaper::scene::Draw(pixels.data(),width,height,mode,phase,x,y,energy,clock.wHour);
    }
    bool Paint(HWND host,HDC dc,const RECT& r){
        if(playing||pixels.empty())Frame(host,r);
        if(pixels.empty())return false;
        BITMAPINFO info{};
        auto& header=info.bmiHeader;
        header.biSize=sizeof(header);header.biWidth=width;header.biHeight=-height;
        header.biPlanes=1;header.biBitCount=32;header.biCompression=BI_RGB;
        const int old=SetStretchBltMode(dc,COLORONCOLOR);
        const int lines=StretchDIBits(dc,0,0,r.right,r.bottom,0,0,width,height,pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
        SetStretchBltMode(dc,old);
        return lines>0;
    }
};
inline Scene* Get(HWND host){return static_cast<Scene*>(GetPropW(host,Property));}
inline void Clear(HWND host){
    if(auto* state=Get(host)){KillTimer(host,Timer);RemovePropW(host,Property);delete state;}
}
inline void Pause(HWND host,bool paused){
    if(auto* state=Get(host)){
        if(state->playing==!paused)return;
        state->playing=!paused;
        if(paused){KillTimer(host,Timer);state->meter.Reset();state->refresh=0;}
        else {state->last=GetTickCount64();SetTimer(host,Timer,33,nullptr);}
    }
}
inline void Configure(HWND host,const std::string& path,bool paused){
    auto filename=path.substr(path.find_last_of("/\\")+1);
    const int id=filename=="custom-cove-tide.jpg"?1:filename=="custom-cove-aurora.jpg"?2:filename=="custom-cove-pulse.jpg"?3:0;
    auto* existing=Get(host);
    if(existing && existing->mode!=id)Clear(host);
    if(!id)return;
    if(!Get(host)){
        auto* state=new(std::nothrow) Scene;
        if(!state)return;
        state->mode=id;
        if(!SetPropW(host,Property,state)){delete state;return;}
    }
    Pause(host,paused);
}
}
