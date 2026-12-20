#pragma once
#include "model.hpp"
#include "resources.h"

namespace lp {
// The packaged database contains changes of country code, including gaps.
// Lookup is entirely local. Only the country code or region name enters stats.
template<size_t N>
class CountryIndex {
    using Address=std::array<BYTE,N>;
    struct Entry {Address start;char code[2];};
    vector<Entry> entries;
public:
    void read(const BYTE*& ptr,const BYTE* end) {
        Entry item{};
        entries.reserve(N==4?303000:348000);
        while(ptr<end){
            int tag=*ptr++;
            if(tag==0xfe)return;
            size_t prefix=tag>>4,length=1+(tag&15);
            if(prefix+length>N||size_t(end-ptr)<length+2)throw std::runtime_error("Bad region table");
            std::copy_n(ptr,length,item.start.data()+prefix);
            std::fill(item.start.begin()+prefix+length,item.start.end(),0);
            ptr+=length;
            item.code[0]=char(*ptr++);item.code[1]=char(*ptr++);
            entries.push_back(item);
        }
        throw std::runtime_error("Truncated region table");
    }
    size_t size()const{return entries.size();}
    Str lookup(const Address& address)const {
        auto it=std::upper_bound(entries.begin(),entries.end(),address,[](auto& ip,auto& entry){return ip<entry.start;});
        if(it==entries.begin()||(--it)->code[0]=='-')return L"公网 · 未匹配";
        return Str{wchar_t(it->code[0]),wchar_t(it->code[1])};
    }
};
struct BuiltinRegions {
    CountryIndex<4> v4;
    CountryIndex<16> v6;
    BuiltinRegions(){
        HMODULE app=GetModuleHandleW(nullptr);
        HRSRC res=FindResourceW(app,MAKEINTRESOURCEW(IDR_REGIONS),RT_RCDATA);
        if(!res)return;
        auto data=static_cast<const BYTE*>(LockResource(LoadResource(app,res)));
        if(!data)return;
        const BYTE* end=data+SizeofResource(app,res);
        v4.read(data,end);v6.read(data,end);
    }
};
inline const BuiltinRegions& builtinRegions(){static const BuiltinRegions data;return data;}
inline map<Str,Str>& locations(){static map<Str,Str> codes;return codes;}
inline BOOL CALLBACK enumerateCountries(GEOID id) {
    wchar_t code[6]{},name[128]{};
    if(GetGeoInfoW(id,GEO_ISO2,code,6,0)&&
       GetGeoInfoW(id,GEO_FRIENDLYNAME,name,128,MAKELANGID(LANG_CHINESE,SUBLANG_CHINESE_SIMPLIFIED)))
        locations()[code]=name;
    return TRUE;
}
inline Str regionLabel(const Str& key){
    if(key.size()!=2)return key;
    static const bool loaded=EnumSystemGeoID(GEOCLASS_NATION,0,enumerateCountries);
    if(loaded&&locations().count(key))return locations().at(key)+L"  ·  "+key;
    return key;
}
} // namespace lp
