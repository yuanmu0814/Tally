#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cwctype>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace lp {
using Str = std::wstring;
using i64 = long long;
using std::vector;
using std::map;
using std::to_wstring;
namespace fs = std::filesystem;
namespace cal = std::chrono;
inline constexpr wchar_t productName[]=L"Tally";

inline std::string utf8(const Str& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0, nullptr, nullptr);
    std::string out(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), out.data(), n, nullptr, nullptr);
    return out;
}
inline Str wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), nullptr, 0);
    Str out(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), out.data(), n);
    return out;
}
inline Str lower(Str s) {
    if (!s.empty()) CharLowerBuffW(s.data(), DWORD(s.size()));
    return s;
}
inline Str trim(Str s) {
    auto a=s.find_first_not_of(L" \t\n\r\"");
    if(a==Str::npos) return {};
    return s.substr(a,s.find_last_not_of(L" \t\n\r\"")-a+1);
}
inline Str two(int x) {return (x<10?L"0":L"")+to_wstring(x);}
inline Str number(i64 n) {
    auto s=to_wstring(n);
    for(int i=int(s.size())-3; i>(n<0); i-=3) s.insert(size_t(i),L",");
    return s;
}
inline Str decimal(double n,int p=1) {
    wchar_t s[80]{};
    swprintf(s,80,L"%.*f",p,n);
    return s;
}
inline Str bytes(i64 n,bool bits=false) {
    static const wchar_t* units[]={L"B",L"KB",L"MB",L"GB",L"TB",L"PB",L"EB"};
    static const wchar_t* bitUnits[]={L"b",L"Kb",L"Mb",L"Gb",L"Tb",L"Pb",L"Eb"};
    double v=double(n)*(bits?8:1);
    int k=0;
    while(v>=1000 && k<6) { v/=1000; ++k; }
    return decimal(v, k==0 || v>=100?0:v<10?2:1)+L" "+(bits?bitUnits[k]:units[k]);
}
inline Str duration(i64 ms) {
    i64 s=ms/1000;
    if(s<60) return to_wstring(s)+L" 秒";
    if(s<3600) return to_wstring(s/60)+L" 分 "+to_wstring(s%60)+L" 秒";
    return number(s/3600)+L" 时 "+two(int(s/60%60))+L" 分";
}
inline Str distance(i64 mm) {
    return mm>=1000000 ? decimal(mm/1e6,2)+L" km" :
           mm>=1000?decimal(mm/1000.,2)+L" m":decimal(mm/10.)+L" cm";
}
inline int dayOf(int y,int m,int d) {
    return int(cal::sys_days(cal::year(y)/cal::month(m)/cal::day(d)).time_since_epoch().count());
}
inline int dayOf(SYSTEMTIME s) { return dayOf(s.wYear,s.wMonth,s.wDay); }
inline cal::year_month_day dateOf(int day) {return cal::year_month_day(cal::sys_days(cal::days(day)));}
inline int weekday(int day) {return int(cal::weekday(cal::sys_days(cal::days(day))).iso_encoding())-1;}
inline int monthStart(int day,int delta=0) {
    auto d=dateOf(day);
    return int(cal::sys_days((d.year()/d.month()+cal::months(delta))/1).time_since_epoch().count());
}
inline int monthsBefore(int day,int months){
    auto d=dateOf(day);
    int start=monthStart(day,-months);
    return std::min(start+int(unsigned(d.day()))-1,monthStart(start,1)-1);
}
inline SYSTEMTIME localTime() { SYSTEMTIME s{}; GetLocalTime(&s); return s; }
inline int today() {return dayOf(localTime());}
inline SYSTEMTIME systemDay(int day) {
    auto d=dateOf(day);
    SYSTEMTIME s{}; s.wYear=WORD(int(d.year())); s.wMonth=WORD(unsigned(d.month())); s.wDay=WORD(unsigned(d.day()));
    return s;
}
inline Str date(int day,bool shortDate=false) {
    auto s=systemDay(day);
    return (shortDate?L"":to_wstring(s.wYear)+L"-")+two(s.wMonth)+L"-"+two(s.wDay);
}
inline Str clockText(SYSTEMTIME t,bool seconds=true) {
    return two(t.wHour)+L":"+two(t.wMinute)+(seconds?L":"+two(t.wSecond):L"");
}
inline Str timestamp(SYSTEMTIME t) {return date(dayOf(t))+L" "+clockText(t);}
inline int localHour(SYSTEMTIME t) {return dayOf(t)*24+t.wHour;}
// Schedule by the local clock so sleeping through a boundary produces one catch-up.
inline constexpr std::array<int,4> snapshotIntervals={1,6,24,0};
inline const vector<Str> snapshotLabels={L"每小时",L"每 6 小时",L"每天",L"关闭"};
inline int snapshotIndex(int hours) {
    auto it=std::find(snapshotIntervals.begin(),snapshotIntervals.end(),hours);
    return it==snapshotIntervals.end()?3:int(it-snapshotIntervals.begin());
}
inline bool snapshotDue(int hours,int previous,int now) {
    return hours>0 && previous/hours<now/hours;
}
struct Range {
    int a=0,b=0;
    bool has(int day) const {return a<=day && b>=day;}
    int days() const {return b-a+1;}
    bool operator==(const Range&) const=default;
};
inline const vector<Str> periods={L"今天",L"昨天",L"本周",L"本月",L"最近 6 个月",L"今年",L"全部",L"自定义"};
inline Range rangeOf(int p,int now,int first,Range custom) {
    switch(p) {
    case 1: return {now-1,now-1};
    case 2: return {now-weekday(now),now};
    case 3: return {monthStart(now),now};
    case 4: return {monthStart(now,-5),now};
    case 5: return {dayOf(int(dateOf(now).year()),1,1),now};
    case 6: return {std::min(first,now),now};
    case 7: return custom;
    default:return {now,now};
    }
}

// The on-disk IDs are stable. Per-key, shortcut and heat cells are daily
// histograms. Hourly totals never include a key identity or a coordinate.
enum Group {Total,Apps,Keyboard,Shortcuts,Heat,Nics,TcpApps,Places,Ports};
enum Field {Keys,Left,Right,Middle,Side1,Side2,Wheel,Pixels,Millimeters,Combos,
            Download,Upload,Active,Idle,Running,Connections,Measured,Count};
constexpr int gridW=256,gridH=144,numEnter=256;
// The high bits identify this on-disk grid. Cell indices are row-major.
constexpr int heatField(int cell){return (1<<16)+cell;}
constexpr bool isHeatField(int f){return f>=heatField(0)&&f<heatField(gridW*gridH);}
static_assert(gridW*gridH<=(1<<16));
inline Str gridSize(){return to_wstring(gridW)+L" × "+to_wstring(gridH);}
enum Mod {Ctrl=1,Alt=2,Shift=4,Win=8};
struct Stats {
    std::array<i64,Count> v{};
    i64& operator[](int f){return v.at(f);}
    i64 operator[](int f)const{return v.at(f);}
    i64 clicks() const{return v[Left]+v[Right]+v[Middle]+v[Side1]+v[Side2];}
    i64 up() const{return v[Active]+v[Idle];}
    i64 traffic() const{return v[Download]+v[Upload];}
    Stats& operator+=(const Stats& b) {
        for(int i=0;i<Count;++i) v[i]+=b.v[i];
        return *this;
    }
    Stats operator-(const Stats& b)const {
        Stats r;
        for(int i=0;i<Count;++i)r[i]=std::max<i64>(0,v[i]-b[i]);
        return r;
    }
    bool empty()const{return std::all_of(v.begin(),v.end(),[](i64 n){return n==0;});}
};
struct Cell {
    int day,hour,group;
    Str name;
    int field;
    auto operator<=>(const Cell&) const=default;
};
using Batch=map<Cell,i64>;
struct Mark {Str time; Stats data;};
struct Boot {i64 id; int day; Str time; i64 longest;};
struct Point {
    Str label;
    double a=0,b=0;
    bool known=true;
};
struct Adapter {
    Str name,ip;
    i64 in=0,out=0,down=0,up=0;
    bool online=false,hardware=false;
};
struct Rate {Str time; i64 down,up;};
struct Host {
    Str name,os,cpu,gpu;
    i64 total=0,free=0,uptime=0;
};
// Fixed-size, premultiplied BGRA. Never serialize the path or the process id.
constexpr int iconSide=64, iconBytes=iconSide*iconSide*4, iconLimit=512;
using AppImages=map<Str,vector<BYTE>>;

struct View {
    Range range;
    Stats sum,now,yesterday,all,pending;
    map<int,Stats> days,hours;
    map<Str,Stats> apps,adapters,tcp,places,ports;
    map<Str,map<int,Stats>> activity;
    map<int,i64> keys,combos,heat;
    vector<Mark> marks;
    vector<Boot> boots;
    int first=0;
    void addHeat(int f,i64 n){
        if(isHeatField(f))heat[f-heatField(0)]+=n;
    }
    void add(int day,int hour,int group,const Str& name,int f,i64 n,int current,const Str& filter) {
        bool selected=range.has(day);
        if(group==Total) {
            all[f]+=n;
            if(day==current) now[f]+=n;
            if(day==current-1)yesterday[f]+=n;
            if(selected) {
                sum[f]+=n; days[day][f]+=n;
                if(range.days()==1) hours[hour][f]+=n;
            }
        } else if(selected) {
            switch(group) {
            case Apps:
                apps[name][f]+=n;
                if(f==Active) activity[name][range.days()==1?hour:day][f]+=n;
                break;
            case Nics:adapters[name][f]+=n;break;
            case TcpApps:tcp[name][f]+=n;break;
            case Places:places[name][f]+=n;break;
            case Ports:ports[name][f]+=n;break;
            case Keyboard:if(filter.empty()||filter==name) keys[f]+=n;break;
            case Shortcuts:if(filter.empty()||filter==name) combos[f]+=n;break;
            case Heat:if(filter.empty()||filter==name)addHeat(f,n);break;
            }
        }
    }
};
struct Options {
    bool consent=false,enabled=false,keyboard=true,mouse=true,network=true,uptime=true;
    bool app=true,keyMap=true,mouseMap=true,shortcuts=true,tcp=true,estats=false;
    bool trimHeat=false,tray=true,startHidden=false,virtualNics=false,motion=true;
    bool worldMap=true;
    int idleMinutes=5,ppi=96,snapshotHours=1;
    Str ignore;
    std::set<Str> excluded;
    void parseExcluded() {
        excluded.clear();
        Str s=ignore;
        for(auto& c:s) if(c==L'\n'||c==L','||c==L'，'||c==L'；') c=L';';
        std::wistringstream in(s);
        while(std::getline(in,s,L';')) if(!trim(s).empty()) excluded.insert(lower(trim(s)));
        // Keep an explicit exclusion of the app itself effective after renaming.
        if(excluded.contains(L"localpulse.exe"))excluded.insert(L"tally.exe");
    }
    template<class F> void each(F visit) {
        visit("consent",consent);visit("enabled",enabled);visit("keyboard",keyboard);
        visit("mouse",mouse);visit("network",network);visit("uptime",uptime);
        visit("app",app);visit("keyMap",keyMap);visit("mouseMap",mouseMap);
        visit("shortcuts",shortcuts);visit("tcp",tcp);visit("estats",estats);
        visit("trimHeat",trimHeat);visit("tray",tray);visit("startHidden",startHidden);
        visit("snapshotHours",snapshotHours);visit("virtualNics",virtualNics);
        visit("motion",motion);
        visit("worldMap",worldMap);
        visit("idleMinutes",idleMinutes);visit("ppi",ppi);
    }
};

inline Str keyName(int vk) {
    static const map<int,Str> names={{VK_LCONTROL,L"左 Ctrl"},{VK_RCONTROL,L"右 Ctrl"},{VK_LSHIFT,L"左 Shift"},
        {VK_RSHIFT,L"右 Shift"},{VK_LMENU,L"左 Alt"},{VK_RMENU,L"右 Alt"},{VK_LWIN,L"左 Win"},{VK_RWIN,L"右 Win"},
        {VK_SPACE,L"Space"},{VK_OEM_1,L";"},{VK_OEM_2,L"/"},{VK_OEM_3,L"\x60"},{VK_OEM_4,L"["},
        {VK_OEM_5,L"\\"},{VK_OEM_6,L"]"},{VK_OEM_7,L"'"},{VK_OEM_PLUS,L"="},{VK_OEM_MINUS,L"-"},
        {VK_OEM_COMMA,L","},{VK_OEM_PERIOD,L"."},{VK_TAB,L"Tab"},{VK_BACK,L"Backspace"},
        {VK_RETURN,L"Enter"},{numEnter,L"Num Enter"},{VK_CAPITAL,L"Caps Lock"},{VK_ESCAPE,L"Esc"},
        {VK_DELETE,L"Delete"},{VK_INSERT,L"Insert"},{VK_HOME,L"Home"},{VK_END,L"End"},{VK_PRIOR,L"Page Up"},
        {VK_NEXT,L"Page Down"},{VK_LEFT,L"←"},{VK_UP,L"↑"},{VK_RIGHT,L"→"},{VK_DOWN,L"↓"},
        {VK_NUMLOCK,L"Num Lock"},{VK_SCROLL,L"Scroll Lock"},{VK_SNAPSHOT,L"PrtSc"},{VK_PAUSE,L"Pause"},
        {VK_APPS,L"Menu"},{VK_DIVIDE,L"Num /"},{VK_MULTIPLY,L"Num *"},{VK_SUBTRACT,L"Num -"},
        {VK_ADD,L"Num +"},{VK_DECIMAL,L"Num ."}};
    if(auto it=names.find(vk);it!=names.end()) return it->second;
    if((vk>='A'&&vk<='Z')||(vk>='0'&&vk<='9'))return Str(1,wchar_t(vk));
    if(vk>=VK_F1&&vk<=VK_F24)return L"F"+to_wstring(vk-VK_F1+1);
    if(vk>=VK_NUMPAD0&&vk<=VK_NUMPAD9)return L"Num "+to_wstring(vk-VK_NUMPAD0);
    return L"VK "+to_wstring(vk);
}
inline Str shortcutName(int code) {
    int m=code>>9;
    Str s;
    if(m&Ctrl)s+=L"Ctrl + ";
    if(m&Alt)s+=L"Alt + ";
    if(m&Shift)s+=L"Shift + ";
    if(m&Win)s+=L"Win + ";
    return s+keyName(code&511);
}
inline int modifier(int v) {
    if(v==VK_LCONTROL||v==VK_RCONTROL||v==VK_CONTROL)return Ctrl;
    if(v==VK_LMENU||v==VK_RMENU||v==VK_MENU)return Alt;
    if(v==VK_LSHIFT||v==VK_RSHIFT||v==VK_SHIFT)return Shift;
    if(v==VK_LWIN||v==VK_RWIN)return Win;
    return 0;
}
inline int gridCell(double x,double y,double w,double h) {
    return int(std::clamp(y*gridH/std::max(h,1.),0.,double(gridH-1)))*gridW+
           int(std::clamp(x*gridW/std::max(w,1.),0.,double(gridW-1)));
}

// Accumulate each event immediately. No text conversion or input-event log.
struct Aggregator {
    Options options;
    std::function<void(const Str&,const Str&,HANDLE)> onImage;
    Batch batch;
    Stats interval;
    int day=0,hour=0;
    void setTime(SYSTEMTIME t) {day=dayOf(t);hour=t.wHour;}
    void inc(int g,const Str& name,int f,i64 n,int h=-1) {
        if(n>0)batch[{day,h<0?hour:h,g,name,f}]+=n;
    }
    void total(int f,i64 n,const Str& app={}) {
        interval[f]+=n;
        inc(Total,{},f,n);
        if(options.app&&!app.empty())inc(Apps,app,f,n);
    }
    void key(int vk,int mods,const Str& app) {
        if(!options.keyboard||vk<1||vk>numEnter||vk==255)return;
        total(Keys,1,app);
        const Str& name=options.app?app:Str();
        if(options.keyMap)inc(Keyboard,name,vk,1,0);
        if(options.shortcuts&&!modifier(vk)&&(mods&(Ctrl|Alt|Win))) {
            total(Combos,1,app);
            inc(Shortcuts,name,(mods<<9)|vk,1,0);
        }
    }
    void click(int button,int cell,const Str& app) {
        if(!options.mouse)return;
        total(button,1,app);
        if(options.mouseMap&&cell>=0&&cell<gridW*gridH)inc(Heat,options.app?app:Str(),heatField(cell),1,0);
    }
};
} // namespace lp
