#pragma once
// Adapted from EcoPaste internal/clipboard/secrets.go (93ea338, Apache-2.0).
// Changes: bounded UTF-16 scan instead of Go regexes, additional password labels.
// See third_party/EcoPaste for attribution and license.
#include <string_view>
#include <string>
#include <cwctype>

namespace lume::platform::windows {
inline bool ClipboardSensitive(std::wstring_view raw) {
    std::wstring s(raw);
    for(auto& c:s) if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';
    if(s.find(L"-----begin ")!=s.npos&&s.find(L"private key-----")!=s.npos)return true;
    const auto word=[](wchar_t c){return (c>=L'a'&&c<=L'z')||(c>=L'0'&&c<=L'9')||c==L'_';};
    const auto length=[&](size_t p){
        const auto start=p;
        while(p<s.size()&&(word(s[p])||s[p]==L'-'))++p;
        return p-start;
    };
    for(size_t pos=0;pos<s.size();++pos){
        if(pos&&word(s[pos-1]))continue;
        if(!word(s[pos])&&s[pos]!=L'密'&&s[pos]!=L'口')continue;
        const auto starts=[&](std::wstring_view p){return s.compare(pos,p.size(),p)==0;};
        if((starts(L"ghp_")||starts(L"gho_")||starts(L"ghu_")||starts(L"ghs_")||starts(L"ghr_"))&&length(pos+4)>=36)return true;
        if(starts(L"github_pat_")&&length(pos+11)>=40)return true;
        if(starts(L"sk-")&&length(pos+3)>=32)return true;
        if((starts(L"xoxb-")||starts(L"xoxa-")||starts(L"xoxp-")||starts(L"xoxr-")||starts(L"xoxs-"))&&length(pos+5)>=20)return true;
        if((starts(L"akia")||starts(L"asia"))&&length(pos+4)==16)return true;
        if(starts(L"eyj")){
            auto i=pos+3,n=length(i);i+=n;
            if(n>=8&&i<s.size()&&s[i]==L'.'){
                ++i;n=length(i);i+=n;
                if(n>=8&&i<s.size()&&s[i]==L'.'&&length(i+1)>=8)return true;
            }
        }
        for(std::wstring_view key:{L"api_key",L"api-key",L"apikey",L"secret_key",L"secret-key",L"secretkey",
            L"client_secret",L"clientsecret",L"client-secret",L"access_token",L"access-token",L"accesstoken",
            L"refresh-token",L"refresh_token",L"refreshtoken",L"api_token",L"secret_token",L"auth_token",
            L"auth-token",L"authtoken",L"bearer",L"password",L"passwd",L"pwd",L"密码",L"口令"}){
            if(!starts(key))continue;
            size_t p=pos+key.size();
            if(p<s.size()&&s[p]==L'_'&&key.find(L"token")!=key.npos&&length(p+1)>=24)return true;
            if(p<s.size()&&(s[p]==L'"'||s[p]==L'\''))++p;
            while(p<s.size()&&iswspace(s[p]))++p;
            if(p>=s.size())continue;
            if(s[p]==L':'||s[p]==L'='||s[p]==L'：')++p;
            else if(key!=L"bearer"||p==pos+key.size())continue;
            while(p<s.size()&&(iswspace(s[p])||s[p]==L'"'||s[p]==L'\''))++p;
            if(p<s.size())return true;
        }
    }
    return false;
}
}
