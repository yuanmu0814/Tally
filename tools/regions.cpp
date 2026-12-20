// Converts server-country CSV into sorted prefix-compressed change points.
// Every gap is represented by an explicit "--" boundary.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <array>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

template<size_t N> using Address=std::array<unsigned char,N>;
template<size_t N>
Address<N> parse(const std::string& s){
    Address<N> out{};
    if constexpr(N==4){
        auto v=std::stoull(s);
        if(v>0xffffffffULL)throw std::runtime_error("IPv4 address exceeds 32 bits");
        for(size_t i=N;i>0;--i){out[i-1]=v&255;v>>=8;}
    } else if(InetPtonA(AF_INET6,s.c_str(),out.data())!=1)throw std::runtime_error("Invalid IPv6");
    return out;
}
template<size_t N>
void pack(const std::string& file,std::ostream& out){
    std::ifstream in(file);
    if(!in)throw std::runtime_error("Missing CSV: "+file);
    Address<N> next{},previous{};
    std::string prior="--";
    int entries=0;
    auto append=[&](Address<N> ip,std::string code){
        if(prior==code)return;
        size_t prefix=0,end=N;
        while(prefix<N-1&&ip[prefix]==previous[prefix])++prefix;
        while(end>prefix+1&&ip[end-1]==0)--end;
        out.put(char((prefix<<4)|(end-prefix-1)));
        out.write(reinterpret_cast<const char*>(ip.data()+prefix),end-prefix);
        out.write(code.data(),2);
        previous=ip;prior=code;++entries;
    };
    std::string line;
    bool more=true;
    while(std::getline(in,line)){
        if(line.empty())continue;
        if(line.back()=='\r')line.pop_back();
        auto pos=line.find(','),end=line.rfind(',');
        if(end==std::string::npos||end==pos||line.size()!=end+3)throw std::runtime_error("Columns");
        auto code=line.substr(end+1);
        if(code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ")!=std::string::npos)throw std::runtime_error("Bad country");
        auto first=parse<N>(line.substr(0,pos)),last=parse<N>(line.substr(pos+1,end-pos-1));
        if(!more||last<first||first<next)throw std::runtime_error("Overlapping or reversed region");
        if(first>next)append(next,"--");
        append(first,code);
        next=last;more=false;
        for(size_t i=N;i>0;--i)if(++next[i-1]){more=true;break;}
    }
    if(more)append(next,"--");
    if(entries==0)throw std::runtime_error("No region data");
    out.put(0xfe); // impossible tag: 15-byte prefix and 15-byte suffix
    std::cout<<file<<" -> "<<entries<<" boundaries\n";
}
int main(){
    try{
        std::ofstream out("assets/regions.bin",std::ios::binary);
        if(!out)throw std::runtime_error("Output unavailable");
        pack<4>("build/server-country-ipv4-num.csv",out);
        pack<16>("build/server-country-ipv6.csv",out);
        return !out;
    }catch(const std::exception& ex){std::cerr<<ex.what()<<"\n";return 1;}
}
