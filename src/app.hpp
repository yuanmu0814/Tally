#pragma once
#include "platform.hpp"
#include "tray_popup.hpp"

namespace lp {
class Application {
    Graphics graphics;
    WindowSurface surface;
    TrayIcon tray;
    TrayPopup trayPopup;
    Store db;
    fs::path folder;
    HWND window=nullptr;
    bool locked=false,sleeping=false,ready=false,notified=false,animating=false,modal=false;
    bool grabbing=false,moved=false;
    XY dragFrom{};
    ULONGLONG savedAt=0;
    int currentHour=0;
    UINT taskbar=0;
    UI ui;
    Collector& a=ui.a;
    Options& opts=ui.a.options;
    bool visible()const{return IsWindowVisible(window)&&!IsIconic(window);}
    void invalidate(){InvalidateRect(window,nullptr,FALSE);}
    void syncAppearance(){
        DWORD on=1,size=sizeof(on);
        RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&on,&size);
        HIGHCONTRASTW high{};high.cbSize=sizeof(high);
        SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(high),&high,0);
        bool hc=(high.dwFlags&HCF_HIGHCONTRASTON)!=0;
        if(hc)on=GetRValue(GetSysColor(COLOR_WINDOW))>128;
        BOOL animationAllowed=TRUE;
        SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animationAllowed,0);
        ui.windowMotion=animationAllowed&&!hc;
        appearance(on==0,hc);
        BOOL night=dark;
        DwmSetWindowAttribute(window,20,&night,sizeof(night));
        COLORREF caption=RGB((paper>>16)&255,(paper>>8)&255,paper&255);
        COLORREF label=RGB((ink>>16)&255,(ink>>8)&255,ink&255);
        DwmSetWindowAttribute(window,35,&caption,sizeof(caption));DwmSetWindowAttribute(window,36,&label,sizeof(label));
        animation();invalidate();
    }
    void animation() {
        bool want=visible()&&a.active&&ui.motion()&&!modal&&!ui.menu.open()&&
            ((ui.page==Overview&&ui.period==0)||(ui.page==Internet&&ui.sub==2&&!ui.chart.frozen));
        if(want==animating)return;
        animating=want;
        if(want)SetTimer(window,2,20,nullptr);
        else KillTimer(window,2);
    }
    ULONGLONG loginReadAt=0;
    HANDLE loginProcess=nullptr;
    login::Mode requested=login::Mode::Off;
    void refreshLogin(){
        ui.startup=login::read();
        loginReadAt=GetTickCount64();
    }
    void loginResult(bool ok){
        refreshLogin();
        if(!ok||!ui.startup.matches(requested)){ui.notify(L"未能更改自启，已重新读取 Windows 设置");return;}
        ui.notify(requested==login::Mode::Off?L"已关闭登录自启":
                  requested==login::Mode::Admin?L"下次登录将以管理员权限启动":L"下次登录将以普通权限启动");
    }
    void changeLogin(bool adminSwitch){
        if(ui.loginPending)return;
        const auto previous=ui.startup;
        refreshLogin();
        const auto& state=ui.startup;
        if(state.task==login::Task::Unknown){error(window,state.issue);return;}
        if(previous.task!=state.task||previous.normal!=state.normal){ui.notify(L"自启状态已刷新，请确认后再操作");return;}
        requested=state.change(adminSwitch);
        try{
            if(requested==login::Mode::Admin){
                if(state.task==login::Task::Other){error(window,L"同名任务与当前用户或安装路径不符，未更改。");return;}
                auto file=login::installed();
                Str msg=L"下次登录 Windows 时，任务计划程序将以管理员权限启动 Tally，用于 TCP 扩展流量统计。"
                    L"\n\n本次运行的权限不会改变。";
                if(!sameProgram(executable(),file))
                    msg+=(fs::exists(file)?Str(L"\n\n将使用已安装的程序：\n"):Str(L"\n\n将复制当前程序到：\n"))+file.wstring();
                if(!confirm(window,L"启用管理员自启",msg))return;
            }
            if(login::needsAdmin(state,requested)&&!ui.adminProcess){
                loginProcess=login::elevate(window,requested);
                ui.loginPending=loginProcess!=nullptr;
                if(!loginProcess){refreshLogin();ui.notify(L"已取消授权，自启设置未更改");}
                return;
            }
            login::apply(requested);
            loginResult(true);
        }catch(const std::exception& e){refreshLogin();error(window,wide(e.what()));}
    }
    void pollLogin(){
        if(loginProcess&&WaitForSingleObject(loginProcess,0)==WAIT_OBJECT_0){
            DWORD code=1;
            GetExitCodeProcess(loginProcess,&code);
            CloseHandle(loginProcess);loginProcess=nullptr;ui.loginPending=false;
            loginResult(code==0);
        }
    }
    void update(){
        if(ui.page!=Preferences||ui.sub!=0)loginReadAt=0;
        else if(!ui.loginPending&&(!loginReadAt||GetTickCount64()-loginReadAt>=4000))refreshLogin();
        ui.read(db);animation();invalidate();
    }
    void flush(){
        a.flush(db);savedAt=GetTickCount64();ui.warning.clear();
        try{ui.icons.save(db);}
        catch(const std::exception&){ui.warning=L"统计已保存，应用图标缓存将在下次保存时重试。";}
    }
    void sync(){
        bool wasActive=a.active;
        if(!sleeping&&!locked&&opts.enabled&&opts.consent) {
            if(opts.app)ui.icons.start(window);
            if(!a.active)a.start(window,db);
        } else if(a.active) {
            try{flush();}catch(...){a.stop();tray.set(window,false);throw;}
            a.stop();
        }
        tray.set(window,a.active);
        if(a.active!=wasActive)ui.chart.reset();
        animation();
    }
    void preferences(Options next,bool restart=true) {
        next.parseExcluded();
        if(restart&&a.active)flush();
        db.saveOptions(next);
        if(restart)a.stop();
        if(opts.app!=next.app||opts.excluded!=next.excluded)ui.icons.restore(db);
        opts=next;
        sync();
    }
    void open() {
        ShowWindow(window,IsIconic(window)?SW_RESTORE:SW_SHOW);
        SetForegroundWindow(window);
        update();
    }
    void hide(){
        if(!tray.shown){tray.set(window,a.active);if(!tray.shown){quit();return;}}
        ShowWindow(window,SW_HIDE);ui.releaseGraphics();animation();
        if(!notified){tray.hint(a.active);notified=true;}
    }
    void finishSession(){
        flush();
        if(opts.snapshotHours)db.mark(timestamp(localTime()));
    }
    void quit() {
        try{finishSession();}
        catch(const std::exception& ex){
            if(!confirm(window,L"保存失败",wide(ex.what())+L"\n仍然退出并丢弃未保存的增量吗？"))return;
        }
        DestroyWindow(window);
    }
    void advanceClock(SYSTEMTIME now) {
        int hour=localHour(now);
        if(hour==currentHour)return;
        int oldDay=currentHour/24,d=dayOf(now);
        bool due=snapshotDue(opts.snapshotHours,currentHour,hour);
        if(due||oldDay!=d)flush();
        if(due)db.mark(timestamp(now));
        if(oldDay!=d){
            if(opts.trimHeat)db.purgeHeat(monthsBefore(d,3));
            if(ui.calendar==monthStart(oldDay))ui.calendar=monthStart(d);
            ui.chart.reset();
        }
        currentHour=hour;
    }
    void tick(){
        auto now=localTime();
        pollLogin();
        advanceClock(now);
        a.tick(now);
        if(GetTickCount64()-savedAt>=15000)flush();
        if(visible()){
            refreshHost(ui.host);
            update();
        }
    }
    void toggle(){
        auto next=opts;
        if(!opts.enabled) {
            if(!opts.keyboard&&!opts.mouse&&!opts.network&&!opts.uptime) {
                ui.go(Preferences,1);ui.notify(L"请先选择至少一个统计项目");return;
            }
            if(!opts.consent){
                Str msg=L"根据设置，程序将在运行期间统计这台电脑的键鼠次数、应用活动、网络和在线时长。"
                    L"\n\n键位、组合键和点击区域按天汇总，不保存输入文本、按键顺序、窗口标题或远端地址。数据只存在这台电脑。"
                    L"\n\n关闭窗口可保留托盘。你可以随时暂停、退出或清除数据。现在开始统计吗？";
                if(!confirm(window,L"启用本机统计",msg))return;
                next.consent=true;
            }
            next.enabled=true;
        }else next.enabled=false;
        preferences(next);
        ui.notify(a.active?L"已开始本机统计":L"已暂停统计");
    }
    void snapshot(){
        flush();
        bool saved=db.mark(timestamp(localTime()));
        ui.notify(saved?L"快照已保存在本机":L"没有需要归档的新数据");
        if(ui.page==Storage)ui.pageIndex=0;
    }
    void exportPage(int mode){
        Str base=Str(productName)+L"-"+ui.title()+L"-"+date(today());
        auto file=mode?fileDialog(window,true,base+L".png",L"png",L"PNG 图片 (*.png)\0*.png\0"):
                       fileDialog(window,true,base+L".csv",L"csv",L"CSV 表格 (*.csv)\0*.csv\0");
        if(file.empty())return;
        if(lower(fs::path(file).extension().wstring())!=(mode?L".png":L".csv")) {
            error(window,L"文件扩展名与导出格式不符。");return;
        }
        ui.read(db);
        if(mode) {
            ui.exporting=true;
            try {
                graphics.png(file,ui.w,ui.h,std::clamp(surface.scale,1.f,2.f),
                    [&](auto rt){ui.draw(graphics,rt);});
            }catch(...){ui.exporting=false;throw;}
            ui.exporting=false;
        } else {
            std::ofstream out(fs::path(file),std::ios::binary);
            writeCsv(out,ui);
        }
        ui.notify(L"已导出 "+fs::path(file).filename().wstring());
    }
    void backup(){
        auto file=fileDialog(window,true,Str(productName)+L"-"+date(today())+L".sqlite",L"sqlite",L"SQLite 数据库 (*.sqlite)\0*.sqlite\0");
        if(file.empty())return;
        if(lower(fs::path(file).extension().wstring())!=L".sqlite"||fs::exists(file)) {
            error(window,L"请选择一个尚不存在的 .sqlite 文件，以免覆盖已有的数据库。");return;
        }
        flush();db.backup(file);ui.notify(L"已备份统计和设置");
    }
    void importRegions(){
        auto file=fileDialog(window,false,{},L"csv",L"IPv4 地区数据 (*.csv)\0*.csv\0");
        if(file.empty())return;
        Regions regions;
        if(!regions.load(file)){error(window,L"没有有效的地址段。请使用 UTF-8 CSV，每行依次为起始 IPv4、结束 IPv4、地区名。");return;}
        auto dest=folder/L"ip-country.csv";
        if(!fs::exists(dest)||!fs::equivalent(file,dest))fs::copy_file(file,dest,fs::copy_options::overwrite_existing);
        a.network.regions=std::move(regions);
        if(a.active&&opts.network){flush();a.stop();sync();}
        ui.notify(L"已导入 "+number(a.network.regions.size())+L" 个地址段");
    }
    void clearData(int choice){
        if(!confirm(window,L"清除数据",L"永久清除"+clearGroups.at(choice)+L"？相关快照的对应字段也会删除，设置不变。\n\n此操作无法撤销。"))return;
        flush();
        db.clear(choice+1);
        ui.icons.restore(db);
        a.stop();ui.appFilter.clear();ui.clearTable();sync();
        ui.notify(L"已清除所选统计数据");
    }
    void setting(int id){
        auto next=opts;
        auto& flag=option(next,id);
        if(!flag&&id==OptTrim&&!confirm(window,L"缩短热力图保存期限",L"立即清除三个月以前的鼠标热区数据，并定期清理？此操作无法撤销。"))return;
        if(!flag&&id==OptEstats&&!confirm(window,L"启用 TCP 扩展统计",L"将请求 Windows 为已建立的 TCP 连接开启字节计数，通常需要管理员权限。"
            L"仅采样存续连接，短连接和 UDP 不包含在内。\n\n程序不会自动提权。是否开启？"))return;
        flag=!flag;
        if(!next.keyboard&&!next.mouse&&!next.uptime&&!next.network)next.enabled=false;
        preferences(next,id<=OptEstats||id==OptVirtual);
        if(id==OptTrim&&opts.trimHeat)db.purgeHeat(monthsBefore(today(),3));
        if(id==OptApp&&!opts.app)ui.appFilter.clear();
    }
    void numeric(bool ppi) {
        auto next=opts;
        int& n=ppi?next.ppi:next.idleMinutes;
        auto result=prompt(window,ppi?L"屏幕像素密度":L"空闲判定",ppi?L"输入 30 至 1000 的整数。只影响此后记录的估算距离。":L"输入 1 至 180 分钟的整数。",to_wstring(n));
        if(!result)return;
        if(result->empty()||result->size()>4||result->find_first_not_of(L"0123456789")!=Str::npos||
            (n=_wtoi(result->c_str()))<(ppi?30:1)||n>(ppi?1000:180)){error(window,L"请输入范围内的整数。");return;}
        preferences(next,false);
    }
    void closeMenu(){
        if(!ui.menu.open())return;
        bool captured=ui.menu.drag&&GetCapture()==window;
        ui.menu.close();
        if(captured)ReleaseCapture();
        animation();invalidate();
    }
    void menuResult(){
        auto& m=ui.menu;
        if(m.result==Dropdown::pending){invalidate();return;}
        Action choice{m.kind,m.result};
        if(m.kind==Period&&m.result==7)ui.custom=m.dates.draft;
        if(m.kind==SelectApp&&m.result>0)choice.value=m.items.at(m.result);
        closeMenu();
        if(choice.arg>=0)action(choice);
    }
    void action(Action act) {
        if(modal||!ready)return;
        if(act.arg<0&&ui.openDropdown(act.cmd)){animation();invalidate();return;}
        modal=true;
        struct Guard{bool& lock;~Guard(){lock=false;}} guard{modal};
        int i=act.arg;
        auto& u=ui;
        switch(act.cmd) {
        case OpenPage:
            if(i!=u.page)u.go(i);
            else if(!u.narrow()&&!tabs[i].empty()){u.childrenOpen=!u.childrenOpen;u.focus=-1;}
            break;
        case ToggleSidebar:u.sidebarMode=u.narrow()?1:2;u.focus=-1;break;
        case Subpage:if(act.value==L"privacy")u.go(Preferences,1);else u.go(u.page,i);break;
        case OpenApp:
            if(act.value==L"uptime")u.go(Uptime,2);
            else {u.appFilter=act.value;u.go(Input,i);}
            break;
        case Period:u.period=i;u.clearTable();break;
        case Toggle:toggle();break;
        case ExportFile:exportPage(i);break;
        case Snapshot:snapshot();break;
        case SnapshotInterval:{
            if(snapshotIntervals.at(i)==opts.snapshotHours)break;
            auto next=opts;
            next.snapshotHours=snapshotIntervals[i];
            preferences(next,false);
            u.notify(opts.snapshotHours?snapshotLabels[i]+L"及退出时自动保存快照":L"已关闭自动快照");
            break;
        }
        case SelectGraph:u.graph=i;u.chart.reset();break;
        case GraphLive:u.liveOverview=i==0;u.chart.reset();break;
        case PlaceMode:{
            if(opts.worldMap==(i==0))break;
            auto next=opts;next.worldMap=i==0;
            preferences(next,false);
            u.focus=-1;u.pageIndex=u.lastPage=0;u.world.reset();
            break;
        }
        case PlaceMetric:u.world.metric=i;break;
        case MapReset:u.world.reset();break;
        case MapZoom:u.world.scaleAt(u.world.area.cx(),u.world.area.cy(),i);break;
        case MapClick:{
            auto selected=i==1?Str{}:u.world.pick(u.mx,u.my);
            u.world.pinned=selected==u.world.pinned?Str{}:selected;
            break;
        }
        case SelectApp:u.appFilter=act.value;u.pageIndex=0;break;
        case KeyValues:u.keyValues=i!=0;break;
        case Layout:u.compact=!u.compact;break;
        case Sort:{
            int selected=u.sortBy<0?u.table().primary:u.sortBy;
            u.ascending=selected==i?!u.ascending:i==0;
            u.sortBy=i;u.pageIndex=0;break;
        }
        case Find:{
            bool places=u.page==Internet&&u.sub==3;
            bool apps=(u.page==Internet&&u.sub==1)||((u.page==Uptime||u.page==Input)&&u.sub==2);
            auto result=prompt(window,places?L"筛选地区":apps?L"筛选应用":L"筛选列表",places?
                L"输入中文名、英文名或地区代码。清空可显示全部地区。":apps?L"输入应用名或进程名，例如「微信」或 Weixin.exe。":L"输入名称的一部分，清空以显示全部。",u.search);
            if(result){u.search=*result;u.pageIndex=0;u.world.reset();}break;
        }
        case RemoveFilter:u.search.clear();u.pageIndex=0;u.world.reset();break;
        case StepPage:u.pageIndex=std::clamp(u.pageIndex+i,0,u.lastPage);break;
        case ActiveOnly:u.onlyActive=!u.onlyActive;u.pageIndex=0;break;
        case Bits:u.bits=i!=0;u.chart.reset();break;
        case Span:u.liveSpan=30<<i;u.chart.reset();break;
        case ChangeMonth:
            u.calendar=i?std::clamp(monthStart(u.calendar,i),dayOf(1970,1,1),monthStart(today())):monthStart(today());
            u.pageIndex=0;break;
        case Option:setting(i);break;
        case Ppi:case IdleDelay:numeric(act.cmd==Ppi);break;
        case Ignore:{
            auto result=prompt(window,L"排除应用",L"填写进程文件名，多个用分号隔开，如 safe.exe;private.exe。排除不改变整机的网络与在线总量。",opts.ignore);
            if(result){auto next=opts;next.ignore=*result;preferences(next);}break;
        }
        case FolderOpen:
            if(INT_PTR(ShellExecuteW(window,L"open",folder.c_str(),nullptr,nullptr,SW_SHOWNORMAL))<=32)
                error(window,L"无法打开数据目录。\n"+folder.wstring());
            break;
        case Backup:backup();break;
        case ClearData:clearData(i);break;
        case ImportRegions:importRegions();break;
        case ResetChart:u.chart.reset();if(u.mapOpen())u.world.reset();break;
        case ChartClick:u.chart.click(u.mx);break;
        case AutoRun:case AdminRun:changeLogin(act.cmd==AdminRun);break;
        case Quit:quit();break;
        default:break;
        }
        modal=false;
        if(ready)update();
    }
    void trayMenu(){
        if(modal)return;
        closeMenu();
        trayPopup.show(window,graphics,a.active);
    }
    void key(WPARAM code) {
        bool ctrl=GetKeyState(VK_CONTROL)<0;
        if(ui.mapOpen()&&!ctrl) {
            if(code==VK_LEFT||code==VK_RIGHT){
                ui.world.step(code==VK_RIGHT?1:-1);invalidate();return;
            }
            if(code==VK_ADD||code==VK_OEM_PLUS){action({MapZoom,1});return;}
            if(code==VK_SUBTRACT||code==VK_OEM_MINUS){action({MapZoom,-1});return;}
        }
        if(code==VK_TAB&&!ctrl&&!ui.hits.empty()) {
            int n=int(ui.hits.size());
            bool reverse=GetKeyState(VK_SHIFT)<0;
            ui.focus=ui.focus<0?(reverse?n-1:0):(ui.focus+n+(reverse?-1:1))%n;
            invalidate();return;
        }
        if(ui.focus>=0&&ui.focus<int(ui.hits.size())){
            auto focused=ui.hits[ui.focus];
            if(focused.action.cmd==MapClick&&focused.action.arg==0&&(code==VK_RETURN||code==VK_SPACE)){
                if(ui.world.pinned.empty())ui.world.step(1);else ui.world.pinned.clear();
                invalidate();return;
            }
            if(focused.action.cmd==ChartClick&&(code==VK_LEFT||code==VK_RIGHT||code==VK_RETURN||code==VK_SPACE)){
                auto& chart=ui.chart;
                int end=chart.offset+(chart.span?chart.span:chart.total)-1;
                if(end>=chart.offset){
                    if(code==VK_RETURN||code==VK_SPACE){
                        if(chart.pin>=0)chart.release();else chart.pin=end;
                    } else chart.pin=chart.pin<0?end:std::clamp(chart.pin+(code==VK_LEFT?-1:1),chart.offset,end);
                    animation();invalidate();
                }
                return;
            }
            if(code==VK_RETURN||code==VK_SPACE){action(focused.action);return;}
        }
        if(code==VK_ESCAPE)ui.focus=-1;
        if(ctrl&&code=='B')action({ToggleSidebar});
        if(ctrl&&code>='1'&&code<='6')action({OpenPage,int(code-'1')});
        if(ctrl&&code=='S')action({Snapshot});
        if(ctrl&&code=='E'&&ui.page!=Preferences)action({ExportFile,-1});
        if(ctrl&&code=='F'&&((ui.page==Input&&ui.sub==2)||(ui.page==Uptime&&ui.sub==2)||(ui.page==Internet&&ui.sub!=0&&ui.sub!=2)))action({Find});
        if(code==VK_ESCAPE||code==VK_END||code=='0')action({ResetChart});
        if(code==VK_PRIOR||code==VK_NEXT)action({StepPage,code==VK_PRIOR?-1:1});
        if(ctrl&&code==VK_TAB&&!tabs[ui.page].empty())action({Subpage,(ui.sub+1)%int(tabs[ui.page].size())});
    }
    LRESULT handle(UINT msg,WPARAM wp,LPARAM lp) {
        if(ready&&msg==taskbar){tray.set(window,a.active,true);if(!tray.shown)open();return 0;}
        switch(msg){
        case WM_ACTIVATE:
            if(ready&&!modal&&LOWORD(wp)!=WA_INACTIVE&&ui.page==Preferences&&ui.sub==0&&!ui.loginPending){
                refreshLogin();invalidate();
            }
            break;
        case WM_SETTINGCHANGE:case WM_THEMECHANGED:
            loginReadAt=0;
            if(ready){closeMenu();syncAppearance();}
            break;
        case WM_KILLFOCUS:case WM_CANCELMODE:case WM_ENTERSIZEMOVE:
            closeMenu();break;
        case WM_ERASEBKGND:return 1;
        case WM_SIZE:
            closeMenu();
            if(wp!=SIZE_MINIMIZED)surface.layout(window,ui);
            if(ready){animation();invalidate();}
            return 0;
        case WM_DPICHANGED:{
            closeMenu();
            auto r=reinterpret_cast<RECT*>(lp);
            SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
            return 0;
        }
        case WM_GETMINMAXINFO:{
            auto p=reinterpret_cast<MINMAXINFO*>(lp);
            p->ptMinTrackSize={820,568};return 0;
        }
        case WM_PAINT:{
            PAINTSTRUCT ps;BeginPaint(window,&ps);
            try{if(ready)surface.paint(window,graphics,ui);}
            catch(...){EndPaint(window,&ps);throw;}
            EndPaint(window,&ps);return 0;
        }
        case iconsReady:
            if(ready&&ui.icons.receive()&&visible())invalidate();
            return 0;
        case WM_INPUT:
            if(ready&&a.active)a.raw(reinterpret_cast<HRAWINPUT>(lp),!IsWindowEnabled(window)||ui.menu.searchable());
            break;
        case WM_TIMER:
            if(!ready)return 0;
            if(wp==1)tick();
            if(wp==2&&visible())invalidate();
            return 0;
        case WM_MOUSEMOVE:{
            ui.mx=GET_X_LPARAM(lp)/surface.scale;ui.my=GET_Y_LPARAM(lp)/surface.scale;
            if(ui.menu.open())ui.menu.point(ui.mx,ui.my);
            else if(grabbing&&ui.mapOpen()){
                float dx=ui.mx-dragFrom.x,dy=ui.my-dragFrom.y;
                if(moved||std::hypot(dx,dy)>=3){
                    moved=true;ui.world.move(dx,dy);dragFrom={ui.mx,ui.my};
                }
            }
            TRACKMOUSEEVENT leave{sizeof(leave),TME_LEAVE,window,0};TrackMouseEvent(&leave);
            invalidate();return 0;
        }
        case WM_SETCURSOR:
            if(LOWORD(lp)==HTCLIENT){
                if(ui.menu.open()){
                    auto& m=ui.menu;
                    auto id=m.at(ui.mx,ui.my);
                    auto cursor=m.searchable()&&id==-1&&m.box.has(ui.mx,ui.my)&&ui.my<m.box.y+49?IDC_IBEAM:
                         id==-1||id==Dropdown::scrollBar?IDC_ARROW:IDC_HAND;
                    SetCursor(LoadCursorW(nullptr,cursor));return TRUE;
                }
                auto command=ui.at(ui.mx,ui.my).cmd;
                SetCursor(LoadCursorW(nullptr,command==ChartClick?IDC_CROSS:command==NoOp?IDC_ARROW:IDC_HAND));return TRUE;
            }break;
        case WM_MOUSELEAVE:
            ui.mx=ui.my=-1;
            if(ui.menu.open()&&!ui.menu.drag)ui.menu.point(-1,-1);
            invalidate();return 0;
        case WM_LBUTTONDOWN:case WM_LBUTTONDBLCLK:{
            float x=GET_X_LPARAM(lp)/surface.scale,y=GET_Y_LPARAM(lp)/surface.scale;
            if(ui.menu.open()){
                ui.menu.press(x,y);
                if(ui.menu.drag)SetCapture(window);
                invalidate();return 0;
            }
            auto hit=ui.at(x,y);
            if(msg==WM_LBUTTONDBLCLK){
                if(hit.cmd==ChartClick||hit.cmd==MapClick){skipRelease=true;action({ResetChart});}
                return 0;
            }
            if(ui.mapOpen()&&ui.world.zoom>1&&hit.cmd==MapClick&&hit.arg==0) {
                dragFrom={x,y};moved=false;grabbing=true;SetCapture(window);
            }
            break;
        }
        case WM_CAPTURECHANGED:grabbing=false;ui.menu.drag=false;break;
        case WM_LBUTTONUP:{
            ui.mx=GET_X_LPARAM(lp)/surface.scale;ui.my=GET_Y_LPARAM(lp)/surface.scale;
            if(ui.menu.open()){
                bool dragging=ui.menu.drag;
                ui.menu.release(ui.mx,ui.my);
                if(dragging&&GetCapture()==window)ReleaseCapture();
                menuResult();return 0;
            }
            ui.focus=-1;
            if(grabbing){grabbing=false;ReleaseCapture();if(moved){invalidate();return 0;}}
            auto hit=ui.at(ui.mx,ui.my);
            if(skipRelease){skipRelease=false;return 0;}
            if(hit.cmd!=NoOp)action(hit);
            return 0;
        }
        case WM_RBUTTONUP:if(ui.menu.open()){closeMenu();return 0;}if(ui.at(ui.mx,ui.my).cmd==ChartClick)action({ResetChart});return 0;
        case WM_MOUSEWHEEL:{
            POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(window,&pt);
            float x=pt.x/surface.scale,y=pt.y/surface.scale;
            int direction=GET_WHEEL_DELTA_WPARAM(wp)>0?1:-1;
            if(ui.menu.open()){
                ui.menu.scroll(-direction);invalidate();return 0;
            }
            if(ui.mapOpen()&&ui.world.area.has(x,y)){
                ui.world.scaleAt(x,y,direction);invalidate();
            } else if(ui.at(x,y).cmd==ChartClick){
                ui.chart.zoom(x,direction,GET_KEYSTATE_WPARAM(wp)&MK_SHIFT);
                animation();invalidate();
            } else if(ui.lastPage)action({StepPage,-direction});
            return 0;
        }
        case WM_KEYDOWN:
            if(ui.menu.open()){
                if(!(lp&(1LL<<30))||(wp!=VK_RETURN&&wp!=VK_SPACE))
                    ui.menu.key(unsigned(wp),GetKeyState(VK_SHIFT)<0,GetKeyState(VK_CONTROL)<0);
                menuResult();return 0;
            }
            if(!(lp&(1LL<<30)))key(wp);
            return 0;
        case WM_CHAR:
            if(ui.menu.searchable()){ui.menu.character(wchar_t(wp));invalidate();return 0;}
            break;
        case trayChoice:{
            int choice=trayPopup.takeChoice();
            if(!ready||modal)return 0;
            if(choice==0)open();
            else if(choice==1)action({Toggle});
            else if(choice==2)action({Snapshot});
            else if(choice==3)action({Quit});
            return 0;
        }
        case trayEvent:
            if(lp==WM_LBUTTONUP)open();
            else if(lp==WM_RBUTTONUP)trayMenu();
            return 0;
        case WM_WTSSESSION_CHANGE:
            if(wp==WTS_SESSION_LOCK||wp==WTS_CONSOLE_DISCONNECT||wp==WTS_REMOTE_DISCONNECT)locked=true;
            if(wp==WTS_SESSION_UNLOCK||wp==WTS_CONSOLE_CONNECT||wp==WTS_REMOTE_CONNECT)locked=false;
            if(ready){sync();update();}return 0;
        case WM_POWERBROADCAST:
            if(wp==PBT_APMSUSPEND)sleeping=true;
            if(wp==PBT_APMRESUMEAUTOMATIC||wp==PBT_APMRESUMESUSPEND)sleeping=false;
            if(ready)sync();
            return TRUE;
        case WM_QUERYENDSESSION:if(ready)flush();return TRUE;
        case WM_ENDSESSION:if(wp&&ready){finishSession();a.stop();tray.remove();}return 0;
        case WM_CLOSE:closeMenu();if(ready&&opts.tray&&opts.consent)hide();else quit();return 0;
        case WM_DESTROY:
            ready=false;trayPopup.close();KillTimer(window,1);KillTimer(window,2);
            WTSUnRegisterSessionNotification(window);a.stop();tray.remove();PostQuitMessage(0);return 0;
        default:break;
        }
        return DefWindowProcW(window,msg,wp,lp);
    }
    bool skipRelease=false;
    static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
        auto self=reinterpret_cast<Application*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(msg==WM_NCCREATE){
            self=static_cast<Application*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
            self->window=h;
            SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));
        }
        if(!self)return DefWindowProcW(h,msg,w,l);
        try{return self->handle(msg,w,l);}
        catch(const std::exception& e){
            self->ui.warning=L"操作失败  ·  "+wide(e.what());
            if(msg!=WM_TIMER&&msg!=WM_PAINT&&msg!=WM_INPUT)error(h,self->ui.warning);
            if(msg==WM_QUERYENDSESSION)return TRUE;
            return 0;
        }
    }
public:
    ~Application(){if(loginProcess)CloseHandle(loginProcess);}
    void create(fs::path dir){
        folder=std::move(dir);
        db.open((folder/L"stats.sqlite").wstring());
        opts=db.loadOptions();
        ui.icons.restore(db);
        a.onImage=[this](const Str& name,const Str& path,HANDLE h){ui.icons.observe(name,path,h);};
        auto now=localTime();
        currentHour=localHour(now);
        if(snapshotDue(opts.snapshotHours,db.lastHour(currentHour),currentHour))db.mark(timestamp(now));
        if(opts.trimHeat)db.purgeHeat(monthsBefore(dayOf(now),3));
        a.network.regions.load(folder/L"ip-country.csv");
        ui.host=machineInfo();ui.adminProcess=login::elevated();
        graphics.init();
        INITCOMMONCONTROLSEX controls{sizeof(controls),ICC_STANDARD_CLASSES};
        InitCommonControlsEx(&controls);
        WNDCLASSEXW wc{};wc.cbSize=sizeof(wc);wc.style=CS_DBLCLKS|CS_HREDRAW|CS_VREDRAW;
        wc.lpfnWndProc=proc;wc.hInstance=module();wc.lpszClassName=className;
        wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        wc.hIcon=LoadIconW(module(),MAKEINTRESOURCEW(IDI_APP));
        wc.hIconSm=HICON(LoadImageW(module(),MAKEINTRESOURCEW(IDI_APP),IMAGE_ICON,16,16,LR_DEFAULTCOLOR|LR_SHARED));
        if(!RegisterClassExW(&wc))throw std::runtime_error("RegisterClassEx failed");
        RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
        UINT dpi=GetDpiForSystem();
        RECT size{0,0,MulDiv(1180,dpi,96),MulDiv(790,dpi,96)};
        AdjustWindowRectExForDpi(&size,WS_OVERLAPPEDWINDOW,FALSE,0,dpi);
        int width=std::min(size.right-size.left,work.right-work.left-20L);
        int height=std::min(size.bottom-size.top,work.bottom-work.top-18L);
        if(!CreateWindowExW(0,className,productName,WS_OVERLAPPEDWINDOW,
               (work.left+work.right-width)/2,(work.top+work.bottom-height)/2,width,height,
               nullptr,nullptr,module(),this))throw std::runtime_error("CreateWindow failed");
        syncAppearance();
        taskbar=RegisterWindowMessageW(L"TaskbarCreated");
        WTSRegisterSessionNotification(window,NOTIFY_FOR_THIS_SESSION);
        savedAt=GetTickCount64();ready=true;sync();update();
        if(!SetTimer(window,1,1000,nullptr))throw std::runtime_error("Timer unavailable");
    }
    int run(){
        if(!opts.startHidden||!opts.consent||!tray.shown)open();
        MSG msg{};
        while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
        return int(msg.wParam);
    }
#ifdef LP_SMOKE
    void smoke();
#endif
};
} // namespace lp
