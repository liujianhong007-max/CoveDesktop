// Offline preview generator. Build from native-rebuild with the command in COVE.md.
#include "platform/windows/widget_ui/widget_scene_painter.h"
#include <wincodec.h>
#include <cstdio>
#include <string>
#include <vector>
namespace ws=lume::platform::windows::widget_scene;
using ws::art::Local;
bool Save(IWICImagingFactory* factory,IWICBitmap* bitmap,const wchar_t* file){
    Local<IWICStream> stream; Local<IWICBitmapEncoder> encoder; Local<IWICBitmapFrameEncode> frame;
    return SUCCEEDED(factory->CreateStream(&stream.p))&&SUCCEEDED(stream->InitializeFromFilename(file,GENERIC_WRITE))&&
        SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder.p))&&
        SUCCEEDED(encoder->Initialize(stream.p,WICBitmapEncoderNoCache))&&SUCCEEDED(encoder->CreateNewFrame(&frame.p,nullptr))&&
        SUCCEEDED(frame->Initialize(nullptr))&&SUCCEEDED(frame->WriteSource(bitmap,nullptr))&&
        SUCCEEDED(frame->Commit())&&SUCCEEDED(encoder->Commit());
}
bool Render(bool proof){
    Local<IWICImagingFactory> wic;Local<ID2D1Factory> factory;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic.p)))||
       FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,&factory.p)))return false;
    const unsigned w=480,h=222;
    for(int i=1;i<=3;++i){
        Local<IWICBitmap> bitmap;Local<ID2D1RenderTarget> target;
        const auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
        if(FAILED(wic->CreateBitmap(w,h,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bitmap.p))||
           FAILED(factory->CreateWicBitmapRenderTarget(bitmap.p,properties,&target.p)))return false;
        target->BeginDraw();
        target->Clear(D2D1::ColorF(0.f,0.f,0.f,0.f));
        ws::PaintScene(target.p,{0,0,w,h},proof?22.f:0.f,i,lume::platform::windows::glass_scope::Clock,false,!proof);
        if(FAILED(target->EndDraw()))return false;
        std::vector<uint32_t> data(w*h);
        if(FAILED(bitmap->CopyPixels(nullptr,4*w,4*w*h,reinterpret_cast<BYTE*>(data.data())))||
            !(data[w*h/2+w/2]>>24)||(proof&&data[0]))return false;
        const auto name=(proof?L"proof-":L"ui/cove-scene-")+std::to_wstring(i)+L".png";
        if(!Save(wic.p,bitmap.p,name.c_str()))return false;
        std::wprintf(L"%ls\n",name.c_str());
    }
    return true;
}
int wmain(int argc,wchar_t**){
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)))return 2;
    const bool ok=Render(argc>1);CoUninitialize();return ok?0:1;
}
