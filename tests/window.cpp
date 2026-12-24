#define LP_SMOKE
#include "app.hpp"
#include <iostream>
#include <cassert>

namespace lp {
void Application::smoke(){
    assert(window&&ready&&!a.active&&!opts.consent);
    assert(FindResourceW(module(),MAKEINTRESOURCEW(IDD_EDIT),RT_DIALOG));
    wchar_t title[64]{};
    GetWindowTextW(window,title,64);
    assert(Str(title)==L"Tally");
    InputDialog text{L"测试",L"内容",L"Tally"};
    auto r=CreateDialogParamW(module(),MAKEINTRESOURCEW(IDD_EDIT),window,textProc,reinterpret_cast<LPARAM>(&text));
    assert(r&&GetWindowTextLengthW(GetDlgItem(r,IDC_VALUE))==int(text.value.size()));
    DestroyWindow(r);
    surface.paint(window,graphics,ui);
    assert(!ui.hits.empty());
    auto click=[&](Command command,int value){
        auto it=std::find_if(ui.hits.begin(),ui.hits.end(),[&](auto& h){
            return h.action.cmd==command&&h.action.arg==value;
        });
        assert(it!=ui.hits.end());
        LPARAM point=MAKELPARAM(int(it->box.cx()*surface.scale),int(it->box.cy()*surface.scale));
        SendMessageW(window,WM_LBUTTONUP,0,point);
        surface.paint(window,graphics,ui);
    };
    click(OpenPage,Input);click(Subpage,1);assert(ui.page==Input&&ui.sub==1);
    auto texture=ui.mouseHeat.texture;
    assert(texture);
    surface.paint(window,graphics,ui);
    assert(ui.mouseHeat.texture.Get()==texture.Get());
    ui.releaseGraphics();
    assert(!ui.mouseHeat.texture);
    surface.paint(window,graphics,ui);
    assert(ui.mouseHeat.texture&&ui.mouseHeat.texture.Get()!=texture.Get());
    texture.Reset();
    assert(std::any_of(ui.hits.begin(),ui.hits.end(),[](auto h){return h.action.cmd==Period&&h.action.arg==-1;}));
    auto clickRow=[&](int i){
        auto row=ui.menu.rowBox(i);
        LPARAM p=MAKELPARAM(int(row.cx()*surface.scale),int(row.cy()*surface.scale));
        SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,p);
        SendMessageW(window,WM_LBUTTONUP,0,p);
        surface.paint(window,graphics,ui);
    };
    click(Period,-1);assert(ui.menu.kind==Period);
    clickRow(7);assert(ui.menu.calendar);
    auto original=ui.custom;
    SendMessageW(window,WM_KEYDOWN,VK_LEFT,0);
    SendMessageW(window,WM_KEYDOWN,VK_RETURN,0);
    SendMessageW(window,WM_KEYDOWN,VK_ESCAPE,0);
    assert(!ui.menu.open()&&ui.custom==original);
    click(Period,-1);clickRow(7);
    for(auto code:{VK_LEFT,VK_RETURN,VK_LEFT,VK_RETURN,VK_RETURN})SendMessageW(window,WM_KEYDOWN,code,0);
    assert(!ui.menu.open()&&ui.period==7&&ui.v.range.days()==2&&ui.v.range.b==original.b-1);
    click(ExportFile,-1);assert(ui.menu.kind==ExportFile);
    SendMessageW(window,WM_LBUTTONUP,0,MAKELPARAM(5,5));
    assert(!ui.menu.open()&&ui.page==Input);
    click(OpenPage,Preferences);
    for(auto cmd:{AutoRun,AdminRun})
        assert(std::count_if(ui.hits.begin(),ui.hits.end(),[&](auto h){return h.action.cmd==cmd;})==1);
    auto observed=ui.startup;
    ui.startup.normal=!observed.normal;
    ui.startup.task=observed.admin()?login::Task::Absent:login::Task::Active;
    SendMessageW(window,WM_ACTIVATE,WA_ACTIVE,0);
    assert(ui.startup.normal==observed.normal&&ui.startup.task==observed.task);
    std::cout<<"PASS: both startup controls and Windows state refresh on activation"<<std::endl;
    click(SnapshotInterval,-1);
    clickRow(1);assert(opts.snapshotHours==6&&db.loadOptions().snapshotHours==6);
    click(SnapshotInterval,-1);clickRow(0);assert(opts.snapshotHours==1);
    click(Subpage,2);click(ClearData,-1);
    // A tall desktop has room below the button. On a short desktop the menu flips.
    const auto& menu=ui.menu;
    assert(menu.kind==ClearData&&menu.box.y>=0&&menu.box.bottom()<=ui.h);
    assert(menu.box.bottom()<menu.trigger.y||menu.box.y>menu.trigger.bottom());
    SendMessageW(window,WM_CANCELMODE,0,0);assert(!ui.menu.open());
    trayMenu();
    std::cout<<"PASS: anchored dropdowns, custom dates, cancel, snapshot intervals and tray popup"<<std::endl;
    click(OpenPage,Input);
    action({Period,3});assert(ui.v.range.a==monthStart(today()));
    bool previous=ui.narrow();click(ToggleSidebar,0);assert(ui.narrow()!=previous);
    SendMessageW(window,WM_KEYDOWN,VK_TAB,0);assert(ui.focus==0);
    SendMessageW(window,WM_KEYDOWN,VK_ESCAPE,0);assert(ui.focus==-1);
    click(ToggleSidebar,0);assert(ui.narrow()==previous);
    click(OpenPage,Internet);click(Subpage,2);assert(ui.sub==2);
    click(Span,2);assert(ui.liveSpan==120);
    a.setTime(localTime());a.inc(Places,L"SG",Connections,10);
    click(Subpage,3);assert(ui.mapOpen());
    assert(ui.world.order.size()==1&&ui.world.labels.size()==1);
    auto label=ui.world.labels.front().first;
    LPARAM center=MAKELPARAM(int(label.cx()*surface.scale),int(label.cy()*surface.scale));
    SendMessageW(window,WM_LBUTTONUP,0,center);assert(ui.world.pinned==L"SG");
    click(MapZoom,1);assert(ui.world.zoom>1);
    auto area=ui.world.area;
    int x=int(area.cx()*surface.scale),y=int(area.cy()*surface.scale);
    SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(x,y));
    SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(x-30,y));
    SendMessageW(window,WM_LBUTTONUP,0,MAKELPARAM(x-30,y));
    assert(ui.world.center.x>0&&ui.world.pinned==L"SG");
    click(MapReset,0);assert(ui.world.zoom==1&&ui.world.pinned.empty());
    click(PlaceMetric,2);assert(ui.world.metric==2);
    click(PlaceMode,1);assert(!db.loadOptions().worldMap);
    click(PlaceMode,0);assert(db.loadOptions().worldMap);
    std::cout<<"PASS: world and list controls, pin, zoom, drag, reset and saved mode"<<std::endl;
    // Resolve only the test executable, with an isolated synthetic application row.
    ui.icons.start(window);
    ui.icons.observe(L"window.exe",executable(),GetCurrentProcess());
    MSG msg{};
    auto deadline=GetTickCount64()+8000;
    while(ui.icons.pending()&&GetTickCount64()<deadline){
        if(PeekMessageW(&msg,window,iconsReady,iconsReady,PM_REMOVE))DispatchMessageW(&msg);
        else Sleep(10);
    }
    assert(!ui.icons.pending());
    a.inc(Apps,L"window.exe",Running,3000);
    flush();assert(db.loadIcons().contains(L"window.exe"));
    ui.go(Uptime,2);update();
    surface.paint(window,graphics,ui);
    ui.icons.releaseGraphics();
    ui.icons.restore(db);
    surface.paint(window,graphics,ui);
    std::cout<<"PASS: background icon ready notification, Direct2D and restored icon"<<std::endl;
    std::cout<<"PASS: hidden Win32 window, Direct2D, controls and navigation, tray="<<tray.shown<<std::endl;
    // No keyboard/mouse registration, process sampling or TCP connection enumeration.
    auto next=opts;
    next.keyboard=next.mouse=next.app=next.tcp=false;
    next.consent=next.enabled=true;
    preferences(next);
    assert(a.active&&!a.rawFailed);
    Sleep(1150);
    tick();
    assert(a.interval.empty()&&a.network.speeds.size()==1&&!a.network.failed);
    assert(!a.network.adapters.empty());
    action({OpenPage,Storage});
    action({Snapshot});
    assert(!ui.v.marks.empty()&&ui.v.all.up()>=1000&&ui.v.pending.empty());
    std::cout<<"PASS: local adapter counters, uptime, snapshot, adapters="<<a.network.adapters.size()<<std::endl;
    SendMessageW(window,WM_WTSSESSION_CHANGE,WTS_SESSION_LOCK,0);
    assert(!a.active);
    SendMessageW(window,WM_WTSSESSION_CHANGE,WTS_SESSION_UNLOCK,0);
    assert(a.active);
    action({Toggle});
    assert(!a.active&&!db.loadOptions().enabled);
    auto before=ui.v.all.up();
    Sleep(150);tick();update();
    assert(ui.v.all.up()==before&&!a.active);
    a.total(Keys,7);
    currentHour=localHour(localTime())-3;
    advanceClock(localTime());update();
    assert(ui.v.marks.size()==2&&ui.v.marks.front().data[Keys]==7&&ui.v.pending.empty());
    a.total(Keys,2);
    advanceClock(localTime());update();
    assert(ui.v.marks.size()==2&&ui.v.pending[Keys]==2);
    quit();
    auto history=db.read({today(),today()},today(),L"");
    assert(history.marks.size()==3&&history.marks.front().data[Keys]==2&&history.pending.empty());
    std::cout<<"PASS: catch-up at hour boundary and automatic save on exit"<<std::endl;
    assert(!ready&&!tray.shown);
    std::cout<<"PASS: lock, resume, pause, exit"<<std::endl;
}
}
int main(){
    using namespace lp;
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    WSADATA w{};WSAStartup(MAKEWORD(2,2),&w);
    try{
        auto path=fs::absolute(fs::path("build")/(L"smoke-"+to_wstring(GetTickCount64())));
        if(!fs::create_directory(path))return 2;
        assert(dataFolder(path)==path/L"Tally");
        fs::create_directory(path/L"LocalPulse");
        {Store original;original.open((path/L"LocalPulse"/L"stats.sqlite").wstring());}
        assert(dataFolder(path)==path/L"LocalPulse");
        fs::create_directory(path/L"Tally");
        {Store current;current.open((path/L"Tally"/L"stats.sqlite").wstring());}
        assert(dataFolder(path)==path/L"Tally");
        assert(sameFolderUpgrade(path/L"Tally.exe",(path/L"LocalPulse.exe").wstring()));
        assert(!sameFolderUpgrade(path/L"Tally.exe",(path/L"other"/L"LocalPulse.exe").wstring()));
        assert(!sameFolderUpgrade(path/L"Tally.exe",L""));
        std::cout<<"PASS: Tally data directories and matching previous login path"<<std::endl;
        Application app;app.create(dataFolder(path));app.smoke();
    }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
    WSACleanup();CoUninitialize();
    return 0;
}
