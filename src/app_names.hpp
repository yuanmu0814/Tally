#pragma once
#include "model.hpp"
#include <winver.h>

namespace lp {
inline Str appStem(const Str& name){
    return lower(name).ends_with(L".exe")?name.substr(0,name.size()-4):name;
}
// Keep path-like values, command lines and unexpanded shell resources out of
// the UI and cache. These labels never serve as keys in the statistics.
inline Str cleanTitle(Str text){
    text=trim(text);
    auto folded=lower(text);
    if(text.empty()||text.size()>160||text.front()==L'@'||folded.starts_with(L"ms-resource:")||
       text.find_first_of(L"\\/\"\t\r\n")!=Str::npos||text.find(L'\0')!=Str::npos||
       folded.find(L".exe ")!=Str::npos||folded.ends_with(L".dll"))return {};
    return appStem(text);
}
struct VersionLabels {Str description,product;};
inline VersionLabels versionLabels(const Str& path){
    DWORD n=GetFileVersionInfoSizeW(path.c_str(),nullptr);
    if(!n||n>4*1024*1024)return {};
    vector<BYTE> data(n);
    if(!GetFileVersionInfoW(path.c_str(),0,n,data.data()))return {};
    struct Language {WORD lang,code;};
    vector<Language> pages;
    void* ptr=nullptr;
    UINT len=0;
    if(VerQueryValueW(data.data(),L"\\VarFileInfo\\Translation",&ptr,&len)&&ptr){
        auto first=static_cast<const Language*>(ptr);
        pages.assign(first,first+std::min<size_t>(len/sizeof(Language),128));
        auto priority=[](WORD l){return l==0x804?0:PRIMARYLANGID(l)==LANG_CHINESE?1:l==GetUserDefaultUILanguage()?2:3;};
        std::stable_sort(pages.begin(),pages.end(),[&](auto a,auto b){return priority(a.lang)<priority(b.lang);});
    }
    pages.insert(pages.end(),{{0x0804,1200},{0x0409,1200},{0x0409,1252},{0,1200}});
    auto read=[&](const wchar_t* field)->Str{
        for(auto page:pages){
            wchar_t key[96]{};
            swprintf(key,96,L"\\StringFileInfo\\%04x%04x\\%ls",unsigned(page.lang),unsigned(page.code),field);
            if(!VerQueryValueW(data.data(),key,&ptr,&len)||!ptr||!len)continue;
            auto s=static_cast<const wchar_t*>(ptr);
            auto value=cleanTitle(Str(s,wcsnlen(s,std::min(len,161u))));
            if(!value.empty())return value;
        }
        return {};
    };
    return {read(L"FileDescription"),read(L"ProductName")};
}
inline Str localizedTitle(const Str& key){
    // English Windows installations and older records may have no Chinese
    // resource. Keep the small set of familiar UI names stable in that case.
    static const map<Str,Str> aliases={
        {L"weixin.exe",L"微信"},{L"wechat.exe",L"微信"},
        {L"explorer.exe",L"文件资源管理器"},{L"pickerhost.exe",L"文件选取器"},
        {L"notepad.exe",L"记事本"},{L"windowsterminal.exe",L"Windows 终端"},
        {L"pythonw.exe",L"Python"},{L"python.exe",L"Python"},
        {L"tally.exe",productName},{L"localpulse.exe",L"LocalPulse"}
    };
    if(auto it=aliases.find(key);it!=aliases.end())return it->second;
    if(key.ends_with(L"-previous.exe")){
        for(auto brand:{productName,L"LocalPulse"}){
            auto prefix=lower(brand)+L"-";
            if(!key.starts_with(prefix)||key.size()<=prefix.size()+13)continue;
            auto version=key.substr(prefix.size(),key.size()-prefix.size()-13);
            if(version.find_first_not_of(L"0123456789.")==Str::npos)return Str(brand)+L" "+version;
        }
    }
    return {};
}
inline Str titleOrStem(const Str& name){
    auto local=localizedTitle(lower(name));
    return local.empty()?appStem(name):local;
}
inline Str desktopTitle(const Str& key,const Str& registered,const VersionLabels& file){
    auto shell=cleanTitle(registered);
    auto chinese=[](const Str& s){
        return std::any_of(s.begin(),s.end(),[](auto ch){return ch>=0x3400&&ch<=0x9fff;});
    };
    auto local=localizedTitle(key);
    if(!local.empty())return local;
    if(!shell.empty())return shell;
    auto product=file.product;
    auto p=lower(product);
    if(p.find(L"operating system")!=Str::npos||p.find(L"操作系统")!=Str::npos)product.clear();
    if(!product.empty()&&file.description==product+L" 本地活动统计")return product;
    if(!file.description.empty()&&(!chinese(product)||chinese(file.description)))return file.description;
    return product;
}
} // namespace lp
