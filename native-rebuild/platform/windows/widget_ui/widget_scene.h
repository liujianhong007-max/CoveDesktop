#pragma once
#include "platform/windows/widget_ui/widget_corner.h"

// Artwork is independent of layout, material and the user's saved colors.
// Scope zero is the shared collection. Empty slots follow that collection.
namespace lume::platform::windows::widget_scene {
// The derived slots of kind 16 are reserved for the extra to-do widgets.
inline constexpr uint32_t Spectrum=17;
inline constexpr uint32_t SceneSlots=glass_scope::ForInstance(Spectrum,glass_scope::InstancesPerKind-1)+1;
static_assert(glass_scope::ForInstance(Spectrum,1)>=widget_corner::Scopes);
inline constexpr int Follow=-1, Original=0, Mist=1, Sunset=2, Orbit=3;
inline constexpr glass_scope::Name Components[]={
    {glass_scope::Clock,"clock"},{glass_scope::Calendar,"calendar"},{glass_scope::Weather,"weather"},
    {glass_scope::TodayTodo,"todayTodo"},{glass_scope::Almanac,"almanac"},{glass_scope::Performance,"performance"},
    {glass_scope::Music,"music"},{Spectrum,"spectrum"},{glass_scope::Pomodoro,"pomodoro"},
    {glass_scope::Moments,"moments"},{glass_scope::Countdown,"countdown"},{glass_scope::Organizer,"organizer"},
};
inline constexpr bool Supported(uint32_t scope) {
    for(const auto& c:Components) if(c.scope==glass_scope::KindOf(scope))return true;
    return false;
}
inline auto& Slots(){
    static std::array<std::atomic<int>,SceneSlots> slots{};
    return slots;
}
inline int Resolve(uint32_t scope) {
    if(scope>=Slots().size()||!Supported(scope))return Original;
    const int choice=Slots()[scope].load();
    return choice?choice-1:Slots()[0].load();
}
inline void Notify() {
    EnumThreadWindows(GetCurrentThreadId(),[](HWND window,LPARAM)->BOOL {
        PostMessageW(window,widget_corner::Message(),0,0);
        return TRUE;
    },0);
}
// Layout zero delegates to the original style renderer. Layouts never
// inherit the collection and are local to a single component instance.
inline constexpr int LayoutLimit(uint32_t scope) {
    const auto kind=glass_scope::KindOf(scope);
    if(!Supported(scope))return 0;
    return kind==glass_scope::Clock||kind==glass_scope::Calendar||kind==glass_scope::Weather?3:2;
}
inline auto& LayoutSlots(){
    static std::array<std::atomic<int>,SceneSlots> slots{};
    return slots;
}
inline int Layout(uint32_t scope) {
    return scope<SceneSlots?LayoutSlots()[scope].load():0;
}
inline void SetLayout(uint32_t scope,int value) {
    if(scope<SceneSlots&&value>=0&&value<=LayoutLimit(scope)&&LayoutSlots()[scope].exchange(value)!=value)Notify();
}
inline void Set(uint32_t scope,int scene) {
    if(scope>=Slots().size()||scene>Orbit||scene<(scope?Follow:Original)||(scope&&!Supported(scope)))return;
    const int code=scope?scene+1:scene;
    if(Slots()[scope].exchange(code)!=code)Notify();
}
inline uint32_t Mix(uint32_t a,uint32_t b,float t) {
    const auto channel=[&](unsigned shift){
        return static_cast<uint32_t>(((a>>shift)&255)*(1-t)+((b>>shift)&255)*t+.5f)<<shift;
    };
    return channel(16)|channel(8)|channel(0);
}
inline uint32_t SpectrumColor(int scene,float t) {
    const uint32_t stops[][4]={{0x4bc8ad,0xb4f6df,0xffda88,0x50decb},
        {0xff7099,0xffae67,0xffdf88,0xff6198},{0x62e6ff,0x87a9ff,0xd997ff,0x7efff1}};
    const auto& row=stops[std::clamp(scene,1,3)-1];
    const float pos=std::clamp(t,0.f,1.f)*3;
    const auto i=std::min(2,static_cast<int>(pos));
    return Mix(row[i],row[i+1],pos-i);
}
} // namespace lume::platform::windows::widget_scene
