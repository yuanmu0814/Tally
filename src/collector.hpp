#pragma once
#include "network.hpp"
#include "store.hpp"
#include <dwmapi.h>
#include <ctime>

namespace lp {
inline Str registryText(HKEY root,const wchar_t* path,const wchar_t* key) {
    wchar_t s[1024]{};DWORD size=sizeof(s);
    if(RegGetValueW(root,path,key,RRF_RT_REG_SZ,nullptr,s,&size)!=ERROR_SUCCESS)return {};
    return trim(s);
}
inline void refreshHost(Host& host) {
    MEMORYSTATUSEX info{};
    info.dwLength=sizeof(info);
    if(GlobalMemoryStatusEx(&info)){host.total=info.ullTotalPhys;host.free=info.ullAvailPhys;}
    host.uptime=GetTickCount64();
}
inline Host machineInfo() {
    Host h;
    wchar_t name[MAX_COMPUTERNAME_LENGTH+1]; DWORD n=MAX_COMPUTERNAME_LENGTH+1;
    if(GetComputerNameW(name,&n))h.name=name;
    auto ver=L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    auto build=registryText(HKEY_LOCAL_MACHINE,ver,L"CurrentBuildNumber");
    h.os=(_wtoi(build.c_str())>=22000?L"Windows 11 ":L"Windows 10 ")+
          registryText(HKEY_LOCAL_MACHINE,ver,L"DisplayVersion")+L"  ·  "+build;
    h.cpu=registryText(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",L"ProcessorNameString");
    DISPLAY_DEVICEW display{};display.cb=sizeof(display);
    for(int i=0;EnumDisplayDevicesW(nullptr,i,&display,0);++i)
        if(display.StateFlags&DISPLAY_DEVICE_PRIMARY_DEVICE){h.gpu=display.DeviceString;break;}
    refreshHost(h);return h;
}
inline Boot currentBoot() {
    auto ms=i64(GetTickCount64());
    auto when=std::time(nullptr)-ms/1000;
    std::tm info{};localtime_s(&info,&when);
    SYSTEMTIME t=systemDay(dayOf(1900+info.tm_year,1+info.tm_mon,info.tm_mday));
    t.wHour=WORD(info.tm_hour);t.wMinute=WORD(info.tm_min);t.wSecond=WORD(info.tm_sec);
    return {when,dayOf(t),timestamp(t),ms};
}
inline i64 awakeMs(){
    ULONGLONG v=0;
    if(QueryUnbiasedInterruptTime(&v))return i64(v/10000);
    return i64(GetTickCount64());
}
inline int virtualKey(const RAWKEYBOARD& k) {
    bool ext=k.Flags&RI_KEY_E0;
    switch(k.VKey){
    case VK_SHIFT:return k.MakeCode==0x36?VK_RSHIFT:VK_LSHIFT;
    case VK_CONTROL:return ext?VK_RCONTROL:VK_LCONTROL;
    case VK_MENU:return ext?VK_RMENU:VK_LMENU;
    case VK_RETURN:return ext?numEnter:VK_RETURN;
    default:break;
    }
    if(!ext && !(k.Flags&RI_KEY_E1)) {
        switch(k.VKey) {
        case VK_INSERT:return VK_NUMPAD0;
        case VK_END:return VK_NUMPAD1;
        case VK_DOWN:return VK_NUMPAD2;
        case VK_NEXT:return VK_NUMPAD3;
        case VK_LEFT:return VK_NUMPAD4;
        case VK_CLEAR:return VK_NUMPAD5;
        case VK_RIGHT:return VK_NUMPAD6;
        case VK_HOME:return VK_NUMPAD7;
        case VK_UP:return VK_NUMPAD8;
        case VK_PRIOR:return VK_NUMPAD9;
        case VK_DELETE:return VK_DECIMAL;
        default:break;
        }
    }
    return k.VKey;
}
struct InputState {
    std::array<bool,numEnter+1> pressed{};
    POINT last{};
    bool position=false;
    int wheel=0;
    double pixels=0,mm=0;
    void keyboard(Aggregator& a,const RAWKEYBOARD& k,const Str& app,bool skip) {
        if(k.MakeCode==0xff)return;
        int vk=virtualKey(k);
        if(vk<1||vk>numEnter||vk==255)return;
        bool release=k.Flags&RI_KEY_BREAK;
        bool repeat=pressed[vk];
        pressed[vk]=!release&&vk!=VK_PAUSE;
        if(skip||release||repeat)return;
        int mods=0;
        if(pressed[VK_LCONTROL]||pressed[VK_RCONTROL])mods|=Ctrl;
        if(pressed[VK_LMENU]||pressed[VK_RMENU])mods|=Alt;
        if(pressed[VK_LSHIFT]||pressed[VK_RSHIFT])mods|=Shift;
        if(pressed[VK_LWIN]||pressed[VK_RWIN])mods|=Win;
        a.key(vk,mods,app);
    }
    void mouse(Aggregator& a,const RAWMOUSE& m,const Str& app,bool skip) {
        if(skip){position=false;return;}
        POINT p{};
        if(!GetCursorPos(&p))return;
        mouseAt(a,m,app,p);
    }
    void mouseAt(Aggregator& a,const RAWMOUSE& m,const Str& app,POINT p) {
        if(position){
            double d=std::hypot(double(p.x-last.x),double(p.y-last.y));
            pixels+=d; mm+=d*25.4/a.options.ppi;
            if(pixels>=1){a.total(Pixels,i64(pixels),app);pixels-=std::floor(pixels);}
            if(mm>=1){a.total(Millimeters,i64(mm),app);mm-=std::floor(mm);}
        }
        position=true;last=p;
        USHORT buttons=m.usButtonFlags;
        if(buttons&(RI_MOUSE_WHEEL|RI_MOUSE_HWHEEL)){
            wheel+=std::abs(int(SHORT(m.usButtonData)));
            a.total(Wheel,wheel/WHEEL_DELTA,app);
            wheel%=WHEEL_DELTA;
        }
        if(buttons&(RI_MOUSE_LEFT_BUTTON_DOWN|RI_MOUSE_RIGHT_BUTTON_DOWN|RI_MOUSE_MIDDLE_BUTTON_DOWN|
                    RI_MOUSE_BUTTON_4_DOWN|RI_MOUSE_BUTTON_5_DOWN)) {
            int cell=gridCell(p.x-GetSystemMetrics(SM_XVIRTUALSCREEN),p.y-GetSystemMetrics(SM_YVIRTUALSCREEN),
                              GetSystemMetrics(SM_CXVIRTUALSCREEN),GetSystemMetrics(SM_CYVIRTUALSCREEN));
            constexpr int codes[]={RI_MOUSE_LEFT_BUTTON_DOWN,RI_MOUSE_RIGHT_BUTTON_DOWN,RI_MOUSE_MIDDLE_BUTTON_DOWN,
                                  RI_MOUSE_BUTTON_4_DOWN,RI_MOUSE_BUTTON_5_DOWN};
            for(int i=0;i<5;++i)if(buttons&codes[i])a.click(Left+i,cell,app);
        }
    }
};
class Collector:public Aggregator {
    HWND window=nullptr,front=nullptr;
    DWORD frontPid=0;
    Str appName;
    bool excluded=false;
    std::set<Str> visible;
    i64 lastAwake=0,lastWall=0;
    int ticks=0;
    InputState state;
    void foreground(){
        if(!options.app&&options.excluded.empty()){appName.clear();excluded=false;return;}
        HWND h=GetForegroundWindow();
        DWORD pid=0;
        if(h)GetWindowThreadProcessId(h,&pid);
        if(h==front&&pid==frontPid)return;
        front=h;frontPid=pid;
        appName=pid?processName(pid,*this):L"";
        excluded=options.excluded.count(lower(appName))>0;
    }
    static BOOL CALLBACK collectWindow(HWND h,LPARAM param) {
        if(!IsWindowVisible(h)||GetWindow(h,GW_OWNER)||(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_TOOLWINDOW))return TRUE;
        DWORD cloaked=0;
        if(SUCCEEDED(DwmGetWindowAttribute(h,DWMWA_CLOAKED,&cloaked,sizeof(cloaked)))&&cloaked)return TRUE;
        DWORD id=0;GetWindowThreadProcessId(h,&id);
        if(id)reinterpret_cast<std::set<DWORD>*>(param)->insert(id);
        return TRUE;
    }
    void windows(){
        std::set<DWORD> ids;
        EnumWindows(collectWindow,reinterpret_cast<LPARAM>(&ids));
        visible.clear();
        for(auto pid:ids) {
            auto exe=processName(pid,*this);
            if(!options.excluded.count(lower(exe)))visible.insert(exe);
        }
    }
    void rawDevices(bool on) {
        RAWINPUTDEVICE list[2]{};
        UINT n=0;
        auto add=[&](USHORT usage){list[n++]={1,usage,DWORD(on?RIDEV_INPUTSINK:RIDEV_REMOVE),on?window:nullptr};};
        if(!on||options.keyboard)add(6);
        if(!on||options.mouse)add(2);
        rawFailed=n&&!RegisterRawInputDevices(list,n,sizeof(RAWINPUTDEVICE));
    }
public:
    bool active=false,rawFailed=false;
    std::deque<Stats> recent;
    std::deque<Str> recentLabels;
    ULONGLONG sampleTime=0;
    Network network;
    Boot boot{};
    void stop() {
        if(active)rawDevices(false);
        active=false;state={};front=nullptr;frontPid=0;appName.clear();excluded=false;
        visible.clear();network.reset();ticks=0;recent.clear();recentLabels.clear();interval={};sampleTime=0;
    }
    void start(HWND h,Store& db) {
        stop();
        if(!options.enabled||!options.consent)return;
        window=h;
        auto t=localTime();setTime(t);
        active=true;rawDevices(true);
        if(options.uptime)boot=db.identifyBoot(currentBoot());
        if(options.network)network.poll(*this,0,t);
        lastAwake=awakeMs();lastWall=GetTickCount64();
    }
    void raw(HRAWINPUT input,bool ownDialog=false) {
        if(!active)return;
        RAWINPUT data{}; UINT size=sizeof(data);
        if(GetRawInputData(input,RID_INPUT,&data,&size,sizeof(RAWINPUTHEADER))==UINT(-1))return;
        if(ownDialog){
            if(data.header.dwType==RIM_TYPEKEYBOARD)state.keyboard(*this,data.data.keyboard,{},true);
            state.position=false;return;
        }
        foreground();
        if(data.header.dwType==RIM_TYPEKEYBOARD&&options.keyboard)
            state.keyboard(*this,data.data.keyboard,appName,excluded);
        if(data.header.dwType==RIM_TYPEMOUSE&&options.mouse)
            state.mouse(*this,data.data.mouse,appName,excluded);
    }
    void tick(SYSTEMTIME t) {
        if(!active)return;
        auto now=awakeMs(),wall=i64(GetTickCount64());
        i64 elapsed=now-lastAwake;
        bool gap=wall-lastWall>elapsed+2000||elapsed>30000||elapsed<0;
        lastAwake=now;lastWall=wall;
        if(gap){elapsed=0;network.reset();state={};recent.clear();recentLabels.clear();interval={};}
        setTime(t);
        if(options.uptime) {
            boot.longest=std::max(boot.longest,wall);
            LASTINPUTINFO info{sizeof(info),0};
            bool idle=GetLastInputInfo(&info)&&DWORD(GetTickCount()-info.dwTime)>=DWORD(options.idleMinutes)*60000;
            total(idle?Idle:Active,elapsed);
            if(options.app) {
                foreground();
                if(ticks%5==0)windows();
                if(!appName.empty()&&!excluded) {
                    if(!idle)inc(Apps,appName,Active,elapsed);
                    if(!visible.count(appName))inc(Apps,appName,Running,elapsed);
                }
                for(const auto& app:visible)inc(Apps,app,Running,elapsed);
            }
        }
        if(options.network)network.poll(*this,elapsed,t);
        recent.push_back(interval);recentLabels.push_back(clockText(t));interval={};sampleTime=GetTickCount64();
        if(recent.size()>120){recent.pop_front();recentLabels.pop_front();}
        ++ticks;
    }
    void flush(Store& db) {
        db.flush(batch,active&&options.uptime?&boot:nullptr);
    }
};
} // namespace lp
