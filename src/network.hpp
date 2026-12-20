#pragma once
#include "model.hpp"
#include "regions.hpp"
#include <iphlpapi.h>
#include <netioapi.h>
#include <optional>
#include <cstring>

namespace lp {
class Regions {
    struct Entry { DWORD start,end; Str name; };
    vector<Entry> blocks;
    static std::optional<DWORD> address(const Str& value) {
        auto s=trim(value);
        IN_ADDR v{};
        if(InetPtonW(AF_INET,s.c_str(),&v)==1)return ntohl(v.S_un.S_addr);
        if(s.empty()||s.size()>10||s.find_first_not_of(L"0123456789")!=Str::npos)return {};
        auto n=std::stoull(s);
        if(n>0xffffffffULL)return {};
        return DWORD(n);
    }
public:
    size_t load(const fs::path& file) {
        std::ifstream in(file);
        vector<Entry> ranges;
        std::string line;
        while(std::getline(in,line)){
            if(line.starts_with("\xef\xbb\xbf"))line.erase(0,3);
            std::wistringstream row(wide(line));
            Str a,b,c;
            if(!std::getline(row,a,L',')||!std::getline(row,b,L',')||!std::getline(row,c,L','))continue;
            auto from=address(a),to=address(b);
            c=trim(c);
            if(from&&to&&*from<=*to&&!c.empty()&&c.size()<=80)ranges.push_back({*from,*to,c});
        }
        std::sort(ranges.begin(),ranges.end(),[](auto& a,auto& b){return a.start<b.start;});
        if(ranges.empty())return 0;
        blocks.swap(ranges);
        return blocks.size();
    }
    Str lookup(DWORD v)const {
        if((v>>24)==127)return L"本机回环";
        if((v>>24)==10||(v>>20)==0xac1||(v>>16)==0xc0a8||(v>>16)==0xa9fe||(v>>22)==0x191)return L"局域网";
        auto it=std::upper_bound(blocks.begin(),blocks.end(),v,[](DWORD value,const Entry& e){return value<e.start;});
        if(it!=blocks.begin()&&v<=(--it)->end)return it->name;
        return builtinRegions().v4.lookup({BYTE(v>>24),BYTE(v>>16),BYTE(v>>8),BYTE(v)});
    }
    Str ipv6(const IN6_ADDR& address)const{
        auto p=address.s6_addr;
        if(IN6_IS_ADDR_LOOPBACK(&address))return L"本机回环";
        if(IN6_IS_ADDR_LINKLOCAL(&address)||(p[0]&0xfe)==0xfc)return L"局域网";
        if(IN6_IS_ADDR_V4MAPPED(&address))
            return lookup((DWORD(p[12])<<24)|(DWORD(p[13])<<16)|(DWORD(p[14])<<8)|DWORD(p[15]));
        std::array<BYTE,16> ip{};
        std::copy_n(p,16,ip.data());
        return builtinRegions().v6.lookup(ip);
    }
    size_t size() const {return blocks.size();}
};
inline Str portLabel(unsigned p) {
    static const map<unsigned,Str> service={{20,L"FTP"},{21,L"FTP"},{22,L"SSH"},{25,L"SMTP"},{53,L"DNS"},
        {80,L"HTTP"},{110,L"POP3"},{143,L"IMAP"},{443,L"HTTPS"},{445,L"SMB"},{465,L"SMTPS"},
        {587,L"SMTP"},{993,L"IMAPS"},{995,L"POP3S"},{3306,L"MySQL"},{3389,L"RDP"},{5432,L"PostgreSQL"},
        {8080,L"HTTP-alt"},{8443,L"HTTPS-alt"}};
    auto it=service.find(p);
    return L"TCP "+to_wstring(p)+(it==service.end()?L"":L"  ·  "+it->second);
}
inline i64 counterDelta(i64 before,i64 after) {return after>=before?after-before:0;}
inline Str processName(DWORD pid,const Aggregator& a) {
    if(pid==0||pid==4)return L"System";
    HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!h)return L"系统或受保护进程";
    wchar_t path[4096]; DWORD n=4096;
    struct Handle {HANDLE value;~Handle(){CloseHandle(value);}} guard{h};
    // For our own image the loader retains the drive path even in sessions
    // that cannot enumerate DOS devices.
    auto self=pid==GetCurrentProcessId()?GetModuleFileNameW(nullptr,path,n):0;
    if((!self||self==n)&&!QueryFullProcessImageNameW(h,0,path,&n))return L"系统或受保护进程";
    auto name=fs::path(path).filename().wstring();
    const auto& o=a.options;
    if(a.onImage&&o.consent&&o.enabled&&o.app&&!o.excluded.contains(lower(name)))
        a.onImage(name,path,h);
    return name;
}
inline map<DWORD,Str> interfaceAddresses() {
    map<DWORD,Str> ips;
    PMIB_UNICASTIPADDRESS_TABLE table=nullptr;
    if(GetUnicastIpAddressTable(AF_UNSPEC,&table)!=NO_ERROR)return ips;
    for(ULONG i=0;i<table->NumEntries;++i){
        auto& r=table->Table[i];
        auto& a=r.Address;
        bool v4=a.si_family==AF_INET;
        if(!v4&&ips.count(r.InterfaceIndex))continue;
        wchar_t s[64]{};
        void* ptr=v4 ? static_cast<void*>(&a.Ipv4.sin_addr):static_cast<void*>(&a.Ipv6.sin6_addr);
        if(InetNtopW(a.si_family,ptr,s,64))ips[r.InterfaceIndex]=s;
    }
    FreeMibTable(table);
    return ips;
}

class Network {
    struct Totals {i64 in=0,out=0;bool valid=false;};
    map<ULONG64,Totals> previous;
    map<DWORD,Str> ips;
    // Only active socket identities live in memory between polls. No endpoints are persisted.
    map<std::string,Totals> sockets;
    int polls=0;
    template<class Row> Totals tcpStats(Row& row) {
        TCP_ESTATS_DATA_RW_v0 rw{};
        TCP_ESTATS_DATA_ROD_v0 data{};
        auto get=[]{
            if constexpr(std::is_same_v<Row,MIB_TCPROW>)return GetPerTcpConnectionEStats;
            else return GetPerTcp6ConnectionEStats;
        }();
        auto set=[]{
            if constexpr(std::is_same_v<Row,MIB_TCPROW>)return SetPerTcpConnectionEStats;
            else return SetPerTcp6ConnectionEStats;
        }();
        auto read=[&]{return get(&row,TcpConnectionEstatsData,reinterpret_cast<PUCHAR>(&rw),0,sizeof(rw),
                                nullptr,0,0,reinterpret_cast<PUCHAR>(&data),0,sizeof(data));};
        auto result=read();
        if(result==NO_ERROR&&!rw.EnableCollection){
            rw.EnableCollection=TRUE;
            result=set(&row,TcpConnectionEstatsData,reinterpret_cast<PUCHAR>(&rw),0,sizeof(rw),0);
            if(result==NO_ERROR)result=read();
        }
        if(result==ERROR_ACCESS_DENIED)denied=true;
        if(result||!rw.EnableCollection)return {};
        return {i64(data.DataBytesIn),i64(data.DataBytesOut),true};
    }
    template<class Table,class F> void routes(int family,F consume) {
        DWORD size=0;
        auto read=[&](void* p){return GetExtendedTcpTable(p,&size,FALSE,family,TCP_TABLE_OWNER_PID_ALL,0);};
        read(nullptr);
        vector<BYTE> buf;
        for(int i=0;i<3&&size;++i) {
            buf.resize(size);
            auto status=read(buf.data());
            if(status==ERROR_INSUFFICIENT_BUFFER)continue;
            if(status!=NO_ERROR)return;
            auto t=reinterpret_cast<Table*>(buf.data());
            for(DWORD k=0;k<t->dwNumEntries;++k)if(t->table[k].dwState==MIB_TCP_STATE_ESTAB)consume(t->table[k]);
            return;
        }
    }
    void connections(Aggregator& a) {
        map<std::string,Totals> next;
        map<DWORD,Str> processes;
        live.clear();
        auto sample=[&](auto& row,DWORD pid,const Str& region) {
            auto& exe=processes[pid];
            if(exe.empty())exe=a.options.app||!a.options.excluded.empty()?processName(pid,a):L"未按应用统计";
            if(a.options.excluded.count(lower(exe)))return;
            auto id=std::string(reinterpret_cast<const char*>(&row),sizeof(row));
            id.append(reinterpret_cast<const char*>(&pid),sizeof(pid));
            auto old=sockets.find(id);
            Totals t;
            if(a.options.estats&&!denied)t=tcpStats(row);
            next[id]=t;
            bool fresh=old==sockets.end();
            auto add=[&](int group,const Str& label) {
                ++live[group][label];
                if(fresh)a.inc(group,label,Connections,1);
                if(t.valid){
                    a.inc(group,label,Measured,1);
                    if(!fresh&&old->second.valid) {
                        a.inc(group,label,Download,counterDelta(old->second.in,t.in));
                        a.inc(group,label,Upload,counterDelta(old->second.out,t.out));
                    }
                }
            };
            if(a.options.app)add(TcpApps,exe);
            add(Places,region);
            add(Ports,portLabel(ntohs(USHORT(row.dwRemotePort))));
        };
        routes<MIB_TCPTABLE_OWNER_PID>(AF_INET,[&](auto& r){
            MIB_TCPROW row{r.dwState,r.dwLocalAddr,r.dwLocalPort,r.dwRemoteAddr,r.dwRemotePort};
            sample(row,r.dwOwningPid,regions.lookup(ntohl(r.dwRemoteAddr)));
        });
        routes<MIB_TCP6TABLE_OWNER_PID>(AF_INET6,[&](auto& r){
            MIB_TCP6ROW row{};
            row.State=r.dwState;row.dwLocalPort=r.dwLocalPort;row.dwRemotePort=r.dwRemotePort;
            row.dwLocalScopeId=r.dwLocalScopeId;row.dwRemoteScopeId=r.dwRemoteScopeId;
            std::memcpy(&row.LocalAddr,r.ucLocalAddr,16);
            std::memcpy(&row.RemoteAddr,r.ucRemoteAddr,16);
            sample(row,r.dwOwningPid,regions.ipv6(row.RemoteAddr));
        });
        sockets.swap(next);
    }
public:
    Regions regions;
    map<Str,Adapter> adapters;
    map<int,map<Str,int>> live;
    std::deque<Rate> speeds;
    bool denied=false,failed=false;
    void reset() {
        previous.clear();sockets.clear();adapters.clear();live.clear();speeds.clear();
        polls=0;denied=failed=false;
    }
    void poll(Aggregator& a,i64 elapsed,SYSTEMTIME time) {
        if(polls%15==0)ips=interfaceAddresses();
        if(a.options.tcp&&polls%3==0)connections(a);
        ++polls;
        PMIB_IF_TABLE2 table=nullptr;
        failed=GetIfTable2(&table)!=NO_ERROR;
        if(failed){previous.clear();return;}
        map<ULONG64,Totals> next;
        Rate rate{clockText(time),0,0};
        adapters.clear();
        bool hardwareUp=false;
        for(ULONG i=0;i<table->NumEntries;++i) {
            auto& r=table->Table[i];
            if(r.OperStatus==IfOperStatusUp&&r.InterfaceAndOperStatusFlags.HardwareInterface&&
               !r.InterfaceAndOperStatusFlags.FilterInterface)hardwareUp=true;
        }
        for(ULONG i=0;i<table->NumEntries;++i){
            auto& r=table->Table[i];
            if(r.Type==IF_TYPE_SOFTWARE_LOOPBACK||r.InterfaceAndOperStatusFlags.FilterInterface)continue;
            bool hw=r.InterfaceAndOperStatusFlags.HardwareInterface;
            if(hardwareUp&&!hw&&!a.options.virtualNics)continue;
            ULONG64 id=r.InterfaceLuid.Value;
            Str name=r.Alias;
            if(name.empty())name=r.Description;
            auto& nic=adapters[name];
            nic={name,ips[r.InterfaceIndex],i64(r.InOctets),i64(r.OutOctets),0,0,r.OperStatus==IfOperStatusUp,hw};
            if(!nic.online)continue;
            next[id]={nic.in,nic.out,true};
            auto it=previous.find(id);
            if(it==previous.end()||elapsed<=0)continue;
            i64 dl=counterDelta(it->second.in,nic.in),ul=counterDelta(it->second.out,nic.out);
            a.inc(Nics,name,Download,dl);a.inc(Nics,name,Upload,ul);
            a.total(Download,dl);a.total(Upload,ul);
            nic.down=dl*1000/elapsed;nic.up=ul*1000/elapsed;
            rate.down+=nic.down;rate.up+=nic.up;
        }
        FreeMibTable(table);
        previous.swap(next);
        if(elapsed>0)speeds.push_back(rate);
        if(speeds.size()>120)speeds.pop_front();
    }
};
} // namespace lp
