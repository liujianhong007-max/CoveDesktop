#pragma once
#include <string>
#include <cwchar>

namespace lume::platform::windows {
// Match the desktop player aliases from Lume 1.2.0's domestic_player table.
// Never identify a browser by its song title or take over an active session.
inline const char* DomesticSession(std::wstring app){
    const auto slash=app.find_last_of(L"\\/");
    if(slash!=std::wstring::npos)app.erase(0,slash+1);
    if(app.size()>4&&!_wcsicmp(app.c_str()+app.size()-4,L".exe"))app.resize(app.size()-4);
    static constexpr struct {const wchar_t* name;const char* exe;} aliases[]={
        {L"cloudmusic","cloudmusic.exe"},{L"QQMusic","qqmusic.exe"},{L"KuGou","kugou.exe"},
        {L"kwmusic","kwmusic.exe"},{L"SodaMusic","sodamusic.exe"},{L"Soda Music","sodamusic.exe"},
        {L"WeSing","wesing.exe"},{L"bodian_pc","bodian_pc.exe"},{L"Bodian","bodian_pc.exe"}};
    for(const auto& entry:aliases)if(!_wcsicmp(app.c_str(),entry.name))return entry.exe;
    return nullptr;
}
}
