#include "export.hpp"
#include <iostream>
#include <cassert>
#include <random>
using namespace lp;
static void checkStartupModes(){
    using login::Mode;
    using login::Task;
    login::State s;
    assert(!s.enabled()&&s.matches(Mode::Off));
    assert(s.change(false)==Mode::Normal&&s.change(true)==Mode::Admin);
    s.normal=true;
    assert(s.matches(Mode::Normal)&&s.change(true)==Mode::Admin&&s.change(false)==Mode::Off);
    s.normal=false;s.task=Task::Active;
    assert(s.enabled()&&s.admin()&&s.matches(Mode::Admin));
    assert(s.change(false)==Mode::Off&&s.change(true)==Mode::Normal);
    s.normal=true;
    assert(!s.adminSelected()&&!s.matches(Mode::Admin)&&!s.matches(Mode::Normal));
    assert(s.change(false)==Mode::Off&&s.change(true)==Mode::Admin);
    s.normal=false;
    for(auto task:{Task::Absent,Task::Disabled,Task::Other,Task::Unknown}){
        s.task=task;
        assert(!s.admin()&&!s.enabled());
    }
    assert(!s.matches(Mode::Off));
    auto sid=login::userSid();
    assert(login::sameUser(sid,sid)&&!login::sameUser(L"",sid));
    assert(login::request(Mode::Admin,sid)!=login::request(Mode::Off,sid));
    assert(login::ourRun(L"C:\\Apps\\TALLY.exe",L"c:\\apps\\Tally.exe",L"C:\\Program Files\\Tally\\Tally.exe"));
    assert(!login::ourRun(L"C:\\Other.exe",L"c:\\apps\\Tally.exe",L"C:\\Program Files\\Tally\\Tally.exe"));
    std::cout<<"PASS: startup modes, duplicate entries, path ownership and unknown state\n";
}
// Optional read-only integration check. Task definitions below exist only in memory.
static void inspectStartup(){
    using namespace lp::login;
    auto current=read();
    std::cout<<"Detected normal="<<current.normal<<", admin="<<current.admin()<<", task="<<int(current.task)
             <<", blocked="<<current.blocked<<", issue="<<utf8(current.issue)<<std::endl;
    assert(current.task!=Task::Unknown);
    auto file=installed();
    if(current.admin()){
        requireProtected(file.parent_path(),true);requireProtected(file,false);
        assert(versionLabels(file.wstring()).product==productName);
    }
    Scheduler scheduler;
    auto def=scheduler.build();
    auto sid=userSid();
    assert(classify(def.Get(),sid,file,true)==Task::Active);
    assert(classify(def.Get(),sid,file,false)==Task::Disabled);
    assert(classify(def.Get(),sid,file.parent_path()/L"other.exe",true)==Task::Other);
    assert(classify(def.Get(),L"S-1-5-18",file,true)==Task::Other);
    ComPtr<ITriggerCollection> triggers;check(def->get_Triggers(&triggers));
    ComPtr<ITrigger> trigger;check(triggers->get_Item(1,&trigger));
    check(trigger->put_Enabled(VARIANT_FALSE));
    assert(classify(def.Get(),sid,file,true)==Task::Disabled);
    check(trigger->put_Enabled(VARIANT_TRUE));
    ComPtr<IPrincipal> who;check(def->get_Principal(&who));
    check(who->put_RunLevel(TASK_RUNLEVEL_LUA));
    assert(classify(def.Get(),sid,file,true)==Task::Other);
    check(who->put_RunLevel(TASK_RUNLEVEL_HIGHEST));
    ComPtr<IActionCollection> actions;check(def->get_Actions(&actions));
    ComPtr<IAction> action;check(actions->Create(TASK_ACTION_EXEC,&action));
    assert(classify(def.Get(),sid,file,true)==Task::Other);
    std::cout<<"PASS: current Windows configuration, in-memory logon task, disabled trigger and mismatched tasks\n";
}
static void checkMouseHeat(){
    MouseHeat image;
    constexpr int w=MouseHeat::width,k=MouseHeat::samples;
    constexpr int mid=gridH/2*gridW+gridW/2;
    constexpr int center=(gridH/2*k+k/2)*w+gridW/2*k+k/2;
    auto& blank=image.image({{-1,42},{gridW*gridH,8},{mid,0}});
    assert(std::all_of(blank.begin(),blank.end(),[](auto p){return p==0xff7678f6;}));
    auto one=image.image({{mid,10}});
    assert(one[center]==0xfffe0806&&one.front()==0xff7678f6);
    assert(one[center-8]==one[center+8]&&one[center-8]==one[center+8*w]);
    assert(one[center+4]!=one[center+12]&&one[center+12]!=one[center+21]);
    assert(one[center+8*k]==0xff7678f6);
    auto two=image.image({{mid,20},{mid+20,100}});
    assert(two[center]!=one[center]&&two[center+20*k]==one[center]);
    assert(two==image.image({{mid,40},{mid+20,200}}));
    auto edge=image.image({{0,1},{gridW*gridH-1,1}});
    assert(edge.front()==edge.back()&&edge.front()!=0xff7678f6&&edge[center]==0xff7678f6);
    assert(image.image({}).at(center)==0xff7678f6);
    std::cout<<"PASS: mouse heat palette, radius, normalization, empty grid and refresh\n";
}
static void checkHeatHistory(){
    constexpr int last=256*144-1;
    assert(gridCell(3839,2159,3840,2160)==last);
    assert(gridCell(14,14,3840,2160)==0&&gridCell(15,14,3840,2160)==1);
    Store seed;seed.open(L":memory:");
    int d=dayOf(2026,12,1);
    Str app=L"a.exe";
    Aggregator a;
    a.day=d;a.total(Left,4,app);
    a.day=d+1;a.total(Left,7,app);
    a.click(Left,0,app);a.click(Left,1,app);a.click(Left,last,app);
    a.click(Left,0,L"b.exe");
    a.day=d+2;a.click(Left,1,app);
    seed.flush(a.batch);
    assert(seed.mark(L"before upgrade"));
    const auto file=L"build/check-heat-upgrade.sqlite";
    seed.backup(file);
    sqlite3* raw=nullptr;
    int rc=sqlite3_open16(file,&raw);
    checkSql(raw,rc);
    // Seed both endpoints of the retired range independently of Store::flush.
    checkSql(raw,sqlite3_exec(raw,"PRAGMA user_version=0",nullptr,nullptr,nullptr));
    {
        Query insert(raw,"INSERT INTO stats VALUES(?,0,4,'a.exe',2303,4),(?,0,4,'a.exe',0,7)");
        insert.bind(1,d);insert.bind(2,d+1);insert.run();
    }
    Store db;db.open(file);
    a.inc(Heat,app,0,9,0);
    db.flush(a.batch);
    {
        Query data(raw,"SELECT count(*),min(f),max(f),sum(n) FROM stats WHERE g=4");
        assert(data.row()&&data.num()==5&&data.num(1)==65536&&data.num(2)==102399&&data.num(3)==5);
        Query schema(raw,"PRAGMA user_version");
        assert(schema.row()&&schema.num()==1);
    }
    sqlite3_close_v2(raw);
    auto old=db.read({d,d},d+2,L"",Heat);
    assert(old.heat.empty()&&old.sum.clicks()==4);
    auto newer=db.read({d+2,d+2},d+2,L"",Heat);
    assert(newer.heat.at(1)==1);
    auto all=db.read({d,d+2},d+2,L"",Heat);
    assert(all.heat.at(0)==2&&all.sum.clicks()==16);
    assert(all.marks.size()==1&&all.marks.front().data.clicks()==16&&all.pending.empty());
    UI u;u.go(Input,1);u.appFilter=app;
    auto& v=u.v;
    v=db.read({d,d+2},d+2,app,Heat);
    assert(v.heat.size()==3&&v.heat.at(0)==1&&v.heat.at(1)==2&&v.heat.at(last)==1);
    assert(v.apps.at(app).clicks()==15);
    Box box{10.5f,20.5f,517.5f,291.f};
    assert(MouseHeat::readout(v,box,12.75f,21)==L"2 次点击");
    assert(MouseHeat::readout(newer,box,12.75f,21)==L"1 次点击");
    assert(MouseHeat::readout(old,box,527.9f,311.4f)==L"0 次点击");
    std::ostringstream csv;writeCsv(csv,u);
    assert(csv.str().find("\"热区\",\"255\",\"143\",\"1\",\"256 × 144\"")!=std::string::npos);
    assert(csv.str().find("64 × 36")==std::string::npos);
    db.purgeHeat(d+2);
    v=db.read({d,d+2},d+2,L"",Heat);
    assert(v.heat.size()==1&&v.heat.at(1)==1&&v.sum.clicks()==16);
    db.clear(1);
    assert(db.read({d,d+2},d+2,L"",Heat).heat.empty());
    std::cout<<"PASS: retired cells deleted, 256x144 heat capture, totals, snapshots, filters, hover and CSV\n";
}
static void verify() {
    auto d=dayOf(2024,3,1);
    assert(date(d-1)==L"2024-02-29");
    assert(monthStart(d,-2)==dayOf(2024,1,1));
    assert(monthsBefore(dayOf(2024,5,31),3)==dayOf(2024,2,29));
    assert(weekday(dayOf(2025,1,6))==0);
    assert(rangeOf(2,d,d,{}).a==dayOf(2024,2,26));
    assert(gridCell(-1,-1,500,500)==0&&gridCell(600,505,500,500)==gridW*gridH-1);
    assert(counterDelta(100,120)==20&&counterDelta(100,2)==0);
    assert(keyboardLayout(false).size()==104&&keyboardLayout(true).size()==87);
    for(auto& p:smooth({{0,6},{10,1},{20,9},{30,2}}))assert(p.y>=.99&&p.y<=9.01);
    Store db;db.open(L":memory:");
    Aggregator a;
    auto& o=a.options;
    assert(!db.loadOptions().enabled);
    o.ignore=L" test.EXE;safe.exe ";o.ppi=144;o.motion=false;
    db.saveOptions(o);auto config=db.loadOptions();
    assert(!config.motion&&config.ppi==144&&config.excluded.count(L"test.exe"));
    a.day=d;a.hour=12;
    InputState state;
    RAWKEYBOARD raw{};
    auto input=[&](int key,int flags=0,bool skip=false){
        raw.VKey=WORD(key);raw.Flags=USHORT(flags);state.keyboard(a,raw,L"测试.exe",skip);
    };
    input(VK_CONTROL);input('C');input('C');input('C',RI_KEY_BREAK);
    input(VK_CONTROL,RI_KEY_BREAK);input('B',0,true);input('B',RI_KEY_BREAK,true);
    a.click(Right,5,L"测试.exe");
    a.total(Active,2000,L"测试.exe");
    a.total(Download,555);
    a.inc(Nics,L"test",Download,555);
    a.hour=13;a.key('A',Shift,L"app.exe");a.click(Left,13,L"app.exe");
    Boot boot{12345,d,L"t",1300};
    db.flush(a.batch,&boot);
    assert(a.batch.empty());
    auto v=db.read({d,d},d,L"测试.exe",Keyboard);
    assert(v.sum[Keys]==3&&v.keys['C']==1&&v.keys.size()==2&&v.sum.clicks()==2);
    assert(v.hours.at(12)[Keys]==2&&v.hours.at(13)[Keys]==1&&v.sum[Combos]==1);
    assert(db.read({d,d},d,L"",Shortcuts).combos.at((Ctrl<<9)|'C')==1);
    assert(db.read({d,d},d,L"app.exe",Heat).heat.at(13)==1);
    assert(db.read({d,d},d,L"",Nics).adapters.at(L"test")[Download]==555);
    assert(db.identifyBoot({12349,d,L"t",1400}).id==boot.id);
    assert(db.mark(L"first")&&!db.mark(L"next"));
    a.key('A',0,L"app.exe");db.flush(a.batch);
    v=db.read({d,d},d,L"",Keyboard);
    assert(v.pending[Keys]==1&&v.all[Keys]==4&&v.keys.at('A')==2);
    a.day++;a.key('X',0,L"app.exe");db.flush(a.batch);
    v=db.read({d+1,d+1},d+1,L"",Keyboard);
    assert(v.now[Keys]==1&&v.yesterday[Keys]==4&&v.all[Keys]==5&&v.pending[Keys]==2);
    assert(db.mark(L"second"));
    db.purgeHeat(d+1);
    assert(db.read({d,d},d,L"",Heat).heat.empty());
    db.clear(1);v=db.read({d,d+1},d+1,L"",Keyboard);
    assert(!v.all[Keys]&&v.all[Download]==555&&v.all[Active]==2000&&v.pending.empty()&&v.marks.size()==1);
    db.clear(2);db.clear(3);assert(db.read({d,d+1},d,L"").all.empty());
    db.clear(4);assert(db.loadOptions().ppi==144);
    assert(quoteCsv(L"=1+1")=="\"'=1+1\"");
    Regions regions;assert(regions.lookup(0x0a000001)==L"局域网");
    assert(builtinRegions().v4.size()==302824&&builtinRegions().v6.size()==347404);
    assert(regions.lookup(0x010000ff)==L"AU"&&regions.lookup(0x01000100)==L"CN");
    IN6_ADDR addr{};
    InetPtonW(AF_INET6,L"2001:200::1",&addr);
    assert(regions.ipv6(addr)==L"JP");
    InetPtonW(AF_INET6,L"2001:201::",&addr);
    assert(regions.ipv6(addr)==L"公网 · 未匹配");
    auto ipfile=fs::path(L"build/test-regions.csv");
    {std::ofstream out(ipfile);out<<"1.2.3.0,1.2.3.255,XX\n167772160,184549375,YY\n";}
    assert(regions.load(ipfile)==2&&regions.lookup(0x01020305)==L"XX");
    auto backup=L"build/check-backup.sqlite";
    db.backup(backup);
    Store copy;copy.open(backup);assert(copy.loadOptions().ppi==144);
    std::cout<<"PASS: aggregation, ranges, filters, shortcuts, storage, snapshots, reset, backup, charts, IPv4/IPv6, CSV\n";
}
static void schedules(){
    Store db;db.open(L":memory:");
    auto opts=db.loadOptions();
    assert(opts.snapshotHours==1);
    for(int hours:snapshotIntervals){
        opts.snapshotHours=hours;
        db.saveOptions(opts);
        assert(db.loadOptions().snapshotHours==hours);
    }
    int d=dayOf(2025,12,31),base=d*24;
    assert(!snapshotDue(0,base,base+48)&&!snapshotDue(1,base,base));
    assert(snapshotDue(1,base,base+1)&&snapshotDue(1,base,base+50));
    assert(!snapshotDue(6,base+7,base+11)&&snapshotDue(6,base+11,base+12));
    assert(!snapshotDue(24,base,base+23)&&snapshotDue(24,base+23,base+24));
    assert(!snapshotDue(1,base+3,base+2));
    UI ui;auto& a=ui.a;
    assert(db.lastHour(base)==base);
    a.day=d;a.hour=23;a.total(Keys,3);a.flush(db);
    assert(db.lastHour(base)==base+23);
    ui.read(db);assert(ui.v.pending[Keys]==3);
    assert(db.mark(L"midnight")&&!db.mark(L"empty"));
    ui.read(db);assert(ui.v.marks.empty()&&ui.v.pending.empty());
    ui.go(Storage);ui.read(db);assert(ui.v.marks.size()==1&&ui.v.marks[0].data[Keys]==3);
    a.day=d+1;a.hour=1;a.total(Keys,2);a.flush(db);
    ui.go(Overview);ui.read(db);
    assert(ui.v.pending[Keys]==2&&ui.v.all[Keys]==5&&ui.v.marks.empty());
    assert(db.mark(L"restart"));ui.go(Storage);ui.read(db);
    assert(ui.v.pending.empty()&&ui.v.marks.size()==2&&ui.v.marks[0].data[Keys]==2);
    db.clear(4);a.total(Keys,1);a.flush(db);ui.read(db);
    assert(ui.v.pending[Keys]==1&&ui.v.marks.empty());
    std::cout<<"PASS: snapshot schedule, missed slots, empty intervals, option persistence and history refresh\n";
}
static void geography(){
    const auto& geo=atlas();
    assert(geo.land.size()==248&&geo.resolve(L"新加坡")==L"SG"&&geo.resolve(L"fr")==L"FR");
    assert(geo.land.at(L"CN").contains(projectEarth(104,35)));
    assert(geo.land.at(L"US").contains(projectEarth(-100,39)));
    assert(geo.land.at(L"GB").contains(projectEarth(-2,54)));
    assert(!geo.land.at(L"ZA").contains(projectEarth(28.3,-29.5))); // Lesotho
    assert(geo.land.at(L"SG").contains(geo.land.at(L"SG").label));
    WorldView w;
    w.area={100,100,960,490};
    w.order={L"CN",L"SG"};
    auto sg=w.screen(geo.land.at(L"SG").label);
    assert(w.pick(sg.x,sg.y)==L"SG");
    w.scaleAt(sg.x,sg.y,1);
    auto after=w.screen(geo.land.at(L"SG").label);
    assert(std::hypot(after.x-sg.x,after.y-sg.y)<.01f);
    w.move(-40,10);w.step(1);assert(w.pinned==L"CN");
    w.step(-1);assert(w.pinned==L"SG");w.reset();assert(w.pinned.empty()&&w.zoom==1);
    assert(w.pick(w.area.cx(),w.area.cy()).empty()); // Gulf of Guinea
    UI ui;ui.go(Internet,3);
    assert(ui.mapOpen());
    auto& p=ui.v.places;
    p[L"US"][Connections]=964;p[L"CN"][Connections]=273;
    p[L"CN"][Measured]=1;p[L"CN"][Download]=1020000000;
    p[L"SG"][Connections]=84;p[L"AU"][Connections]=14;p[L"GB"][Connections]=3;
    p[L"AU"][Measured]=1;
    p[L"本机回环"][Connections]=236;p[L"局域网"][Connections]=9;p[L"自定义区域"][Connections]=1;
    ui.a.network.live[Places]={{L"US",76},{L"CN",12},{L"SG",7},{L"AU",1},{L"本机回环",32}};
    PlaceDataSet data(ui.v,ui.a.network,L"");
    assert(data.count==5&&data.mapped.value(0)==1338&&data.mapped.live==96);
    assert(data.other.value(0)==246&&data.other.live==32);
    assert(data.ranking(0).front()==L"US"&&data.ranking(2).front()==L"CN");
    assert(data.rows.at(L"AU").value(2)==0&&data.rows.at(L"GB").value(2)==-1);
    for(Str term:{L"美国",L"us",L"United States"}){
        ui.search=term;
        auto t=ui.table();assert(t.rows.size()==1&&t.rows.front().cells[1].n==964);
    }
    std::ostringstream csv;writeCsv(csv,ui);
    assert(csv.str().find("964")!=std::string::npos&&csv.str().find("273")==std::string::npos);
    ui.a.options.worldMap=false;ui.search.clear();
    assert(!ui.mapOpen()&&ui.table().rows.size()==8);
    ui.v.places.clear();PlaceDataSet now(ui.v,ui.a.network,L"");
    assert(now.ranking(0).empty()&&now.ranking(1).size()==4);
    std::cout<<"PASS: world map geometry, labels, zoom, TCP and live totals, filters, CSV and unavailable values\n";
}
static void dropdowns(){
    Dropdown m;Box trigger{780,21,176,35};
    m.begin(Period,periods,0,trigger,980,670,{today()-6,today()});
    assert(m.box.y>trigger.bottom()&&m.box.right()==trigger.right());
    m.key(VK_UP);m.key(VK_RETURN);assert(m.calendar);
    auto& d=m.dates;
    int leap=dayOf(2024,2,29);
    d.begin({leap-1,leap},dayOf(2024,3,5));
    d.select(leap);d.select(leap-4);
    assert((d.draft==Range{leap-4,leap}));
    d.turn(1);assert(d.month==leap+1&&!d.allowed(1));
    d.select(leap+8);assert(d.draft.b==leap);
    d.select(leap+2);d.select(leap-1);assert(d.draft.days()==4);
    d.moveTo(0);assert(!d.allowed(-1));
    m.key(VK_ESCAPE);assert(m.result==Dropdown::cancel);
    vector<Str> apps={L"全部应用"};
    for(int i=0;i<120;++i)apps.push_back(L"app-"+to_wstring(i)+L".exe");
    m.begin(SelectApp,apps,117,{26,463,170,34},980,670);
    assert(m.box.x>=0&&m.box.bottom()<m.trigger.y&&m.first<=117&&117<m.first+m.capacity);
    auto thumb=m.thumbBox();
    m.press(thumb.cx(),thumb.cy());assert(m.drag);
    m.point(thumb.cx(),m.trackBox().y);m.release(thumb.cx(),m.trackBox().y);
    assert(!m.drag&&m.first==0&&m.result==Dropdown::pending);
    m.scroll(2);assert(m.first==6);
    for(auto ch:Str(L"APP-115"))m.character(ch);
    assert(m.rows.size()==1&&m.rows.front()==116);
    m.character(L'0');m.key(VK_RETURN);assert(m.result==Dropdown::pending);
    m.character(L'\b');m.key(VK_RETURN);assert(m.result==116);
    m.begin(ExportFile,{L"CSV",L"PNG"},-1,trigger,980,670);
    m.release(5,5);assert(m.result==Dropdown::cancel);
    std::cout<<"PASS: menu geometry, leap day and reversed dates, scroll, keyboard search and cancel\n";
}
static void incremental(){
    Store db; db.open(L":memory:");
    UI u;auto& a=u.a;
    a.setTime(localTime());a.options.ppi=100;
    RAWMOUSE m{};InputState state;
    m.usButtonFlags=RI_MOUSE_WHEEL;m.usButtonData=60;
    state.mouseAt(a,m,L"sample.exe",{100,120});
    m.usButtonFlags|=RI_MOUSE_LEFT_BUTTON_DOWN|RI_MOUSE_BUTTON_5_DOWN;
    state.mouseAt(a,m,L"sample.exe",{160,200});
    for(int i=0;i<4;++i)u.read(db);
    assert(u.v.all.clicks()==2&&u.v.all[Side2]==1&&u.v.sum[Wheel]==1&&u.v.sum[Pixels]==100&&u.v.sum[Millimeters]==25);
    for(int i=1;i<=35;++i){
        a.key('C',Ctrl,L"sample.exe");
        if(i%9==0)a.flush(db);
        if(i%3==0)u.go(Input,i%2);
        u.read(db);u.read(db);
        assert(u.v.all[Keys]==i&&u.v.sum[Combos]==i&&u.v.pending[Keys]==i);
        if(u.group()==Keyboard)assert(u.v.keys.at('C')==i);
        if(u.group()==Heat)assert(u.v.heat.size()==1&&u.v.heat.begin()->second==2);
    }
    a.flush(db);db.mark(L"T");u.go(Input,2);u.read(db);
    std::ostringstream csv;writeCsv(csv,u);
    assert(csv.str().find("\"sample.exe\",\"35\",\"2\",\"35\",\"1\",\"100\",\"25\"")!=std::string::npos);
    assert(u.v.pending.empty());
    u.period=1;u.read(db);assert(u.v.sum.empty());
    u.period=6;u.read(db);assert(u.v.sum[Keys]==35);
    db.clear(1);u.read(db);assert(u.v.all.empty());
    std::cout<<"PASS: synthetic mouse, repeated refresh across commits, filters, snapshot and export parity\n";
}
static void finishIcons(AppIcons& icons){
    auto until=GetTickCount64()+20000;
    while(icons.pending()&&GetTickCount64()<until){
        Sleep(10);icons.receive();
    }
    assert(!icons.pending());
}
static void appIcons(){
    assert(iconName(L"微信.exe")&&!iconName(L"..\\other.exe")&&!iconName(L"\\\\host\\dir\\other.exe"));
    AppIcons cache;
    cache.start(nullptr);
    Aggregator a;
    int calls=0;
    a.onImage=[&](const Str& name,const Str& path,HANDLE p){
        ++calls;cache.observe(name,path,p);
    };
    auto own=processName(GetCurrentProcessId(),a);
    assert(iconName(lower(own))&&!calls);
    a.options.enabled=a.options.consent=true;
    a.options.app=false;processName(GetCurrentProcessId(),a);assert(!calls);
    a.options.app=true;a.options.excluded.insert(lower(own));
    processName(GetCurrentProcessId(),a);cache.lookup(own,a.options);
    assert(!calls&&!cache.pending());
    a.options.excluded.clear();processName(GetCurrentProcessId(),a);
    assert(calls==1&&cache.pending());
    cache.lookup(L"explorer.exe",a.options);
    finishIcons(cache);
    Store db;db.open(L":memory:");
    a.setTime(localTime());a.total(Keys,2,own);
    a.inc(TcpApps,L"explorer.exe",Connections,1);
    db.flush(a.batch);
    auto before=db.revision();
    cache.save(db);
    auto images=db.loadIcons();
    assert(images.size()==2&&images.at(own).size()==iconBytes&&images.at(own)!=images.at(L"explorer.exe"));
    assert(db.loadAppNames().at(own)==L"Tally");
    assert(cache.displayName(L"EXPLORER.exe")==L"文件资源管理器");
    assert(db.revision()==before);
    db.saveIcons({{L"not-observed.exe",images.at(own)},{own,{1,2,3}}});
    assert(db.loadIcons()==images);
    AppIcons restarted;restarted.start(nullptr);restarted.restore(db);
    restarted.lookup(lower(own),a.options);assert(!restarted.pending());
    db.clear(2);
    assert(db.loadIcons().size()==1&&db.loadIcons().contains(own));
    assert(db.loadAppNames().size()==1&&db.loadAppNames().contains(own));
    restarted.lookup(L"cmd.exe",a.options);
    db.clear(4);restarted.restore(db);
    assert(!restarted.pending()&&db.loadIcons().empty()&&db.loadAppNames().empty());
    std::cout<<"PASS: process icons, exclusions, local lookup, stored pixels, cache reuse and cleanup\n";
}
static void applicationNames(){
    assert(titleOrStem(L"TALLY.exe")==L"Tally");
    assert(titleOrStem(L"Tally-1.10-previous.exe")==L"Tally 1.10");
    assert(titleOrStem(L"LocalPulse-1.9-previous.exe")==L"LocalPulse 1.9");
    Options opts;opts.ignore=L"LOCALPULSE.exe";opts.parseExcluded();
    assert(opts.excluded.contains(L"tally.exe"));
    assert(titleOrStem(L"Weixin.exe")==L"微信");
    assert(titleOrStem(L"other.EXE")==L"other");
    assert(desktopTitle(L"studio.exe",L"绘图工具",{L"Helper",L"Vendor"})==L"绘图工具");
    assert(desktopTitle(L"other.exe",L"",{L"Other",L"示例应用"})==L"示例应用");
    assert(cleanTitle(L"C:\\Private\\Example.exe").empty());
    Store db;db.open(L":memory:");
    UI ui;
    auto& a=ui.a;
    a.setTime(localTime());a.options.consent=true;
    for(auto key:{L"alpha.exe",L"beta.exe",L"Weixin.exe"}){
        a.total(Active,60000,key);a.total(Keys,9,key);
        a.inc(TcpApps,key,Connections,2);
    }
    db.flush(a.batch);
    db.saveIcons({},{{L"alpha.exe",L"同名应用"},{L"beta.exe",L"同名应用"},{L"missing.exe",L"缺少记录"}});
    ui.icons.restore(db);
    assert(db.loadAppNames().size()==2);
    for(int p:{Input,Uptime,Internet}){
        ui.go(p,p==Internet?1:2);ui.read(db);
        ui.search=L"同名";
        auto t=ui.table();
        assert(t.rows.size()==2&&t.rows[0].label()==t.rows[1].label()&&t.rows[0].key()!=t.rows[1].key());
        if(p==Input)assert(t.rows[1].action.value==t.rows[1].key());
        ui.search=L"微信";t=ui.table();
        assert(t.rows.size()==1&&t.rows[0].label()==L"微信"&&t.rows[0].key()==L"Weixin.exe");
        ui.search=L"WEIXIN.exe";assert(ui.table().rows.size()==1);
        std::ostringstream csv;writeCsv(csv,ui);
        assert(csv.str().find("Weixin.exe")!=std::string::npos);
    }
    ui.go(Input);ui.read(db);assert(ui.openDropdown(SelectApp));
    auto& menu=ui.menu;
    menu.character(L'微');menu.key(VK_RETURN);
    assert(menu.result>0&&menu.items.at(menu.result)==L"Weixin.exe"&&menu.label(menu.result)==L"微信");
    menu.close();ui.openDropdown(SelectApp);
    for(auto ch:Str(L"BETA"))menu.character(ch);
    menu.key(VK_RETURN);
    assert(menu.result>0&&menu.items.at(menu.result)==L"beta.exe"&&menu.label(menu.result)==L"同名应用");
    std::cout<<"PASS: app labels, same-name processes, localized and raw search, selection and CSV keys\n";
}
// Fixtures are compiled only into this check program. They never access user statistics.
static void preview() {
    appearance(false);Graphics engine;engine.init();
    UI u;
    u.w=1180;u.h=768;
    u.host={L"DESKTOP",L"Windows 11  25H2",L"12th Gen Intel Core i7-12700H",L"Intel Iris Xe Graphics",32LL<<30,18LL<<30,89370000};
    Store db;db.open(L":memory:");
    int now=today();
    fs::create_directories(L"build/preview");
    auto shot=[&](Str name) {
        u.read(db);
        u.exporting=true;
        engine.png(L"build/preview/"+name+L".png",u.w,u.h,1,[&](auto rt){u.draw(engine,rt);});
        u.exporting=false;
        std::ostringstream csv;writeCsv(csv,u);assert(csv.str().size()>6);
    };
    shot(L"first");appearance(true);shot(L"first-dark");appearance(false);
    auto& a=u.a;
    a.options.consent=true;a.options.enabled=true;a.active=true;
    a.boot={1234,now-1,date(now-1)+L" 08:47:15",89370000};
    std::mt19937 rng(52);
    const Str apps[]={L"Code.exe",L"msedge.exe",L"WindowsTerminal.exe",L"explorer.exe",L"Tally.exe",L"notepad.exe"};
    wchar_t self[32768]{};GetModuleFileNameW(nullptr,self,32768);
    u.icons.start(nullptr);
    u.icons.observe(L"Tally.exe",self,GetCurrentProcess());
    for(auto& name:apps)u.icons.lookup(name,a.options);
    finishIcons(u.icons);
    for(int d=now-10;d<=now;++d) {
        a.day=d;
        for(int h=7;h<=21;++h) {
            if(h==12||h==18)continue;
            a.hour=h;
            auto n=100+rng()%980;
            auto name=apps[rng()%6];
            a.total(Keys,n,name);a.total(Left,n/3,name);a.total(Right,n/41,name);
            a.total(Middle,n/76,name);a.total(Side1,n/92,name);
            a.total(Combos,n/12,name);a.total(Wheel,n/2,name);a.total(Millimeters,n*19,name);
            a.total(Pixels,n*72,name);a.total(Active,1000000+rng()%2200000,name);
            a.total(Idle,150000+rng()%140000);
            a.inc(Apps,name,Running,3500000);
            a.total(Download,n*702345);a.total(Upload,n*50000);
            a.inc(Nics,L"以太网",Download,n*702345);a.inc(Nics,L"以太网",Upload,n*50000);
            a.inc(TcpApps,name,Connections,n/40);
            a.inc(Ports,L"TCP 443  ·  HTTPS",Connections,n/40);
            if(d!=now)a.inc(Places,L"局域网",Connections,n/40);
            a.inc(Shortcuts,name,(Ctrl<<9)|int('A'+rng()%26),n/12,0);
        }
        vector<std::pair<int,i64>> weights;
        i64 weightSum=0;
        for(auto& key:keyboardLayout(false)){
            auto count=key.vk==VK_SPACE?1100:key.vk>='A'&&key.vk<='Z'?4+rng()%340:rng()%9;
            weights.emplace_back(key.vk,count);weightSum+=count;
        }
        map<Str,i64> totals;
        for(auto& [cell,n]:a.batch)if(cell.group==Apps&&cell.field==Keys)totals[cell.name]+=n;
        for(auto& [app,n]:totals){
            i64 cumulative=0,previous=0;
            for(auto& [vk,weight]:weights) {
                cumulative+=weight;
                auto target=n*cumulative/weightSum;
                a.inc(Keyboard,app,vk,target-previous,0);
                previous=target;
            }
        }
        for(int i=0;i<95;++i)a.inc(Heat,apps[0],heatField(rng()%(gridW*gridH)),1+rng()%5,0);
        for(int i=0;i<6;++i)a.inc(Heat,apps[0],heatField(rng()%(gridW*gridH)),40+rng()%90,0);
        db.flush(a.batch);
        if(d<now)db.mark(date(d)+L" 23:00:00");
    }
    a.network.adapters[L"以太网"]={L"以太网",L"192.168.1.16",0,0,0,0,true,true};
    for(int i=0;i<120;++i){
        i64 dl=i64(1e6*(.25+std::pow(std::sin(i*.13),6)+std::pow(std::cos(i*.35),8)*.6)+rng()%170000);
        i64 ul=i64(1e6*(.07+std::pow(std::sin(i*.24),6)*.63)+rng()%70000);
        a.network.speeds.push_back({L"14:"+two(i/60)+L":"+two(i%60),dl,ul});
        Stats tick;tick[Keys]=rng()%8;tick[Left]=rng()%5;tick[Download]=dl;tick[Active]=i%27<10?0:1000;
        a.recent.push_back(tick);a.recentLabels.push_back(a.network.speeds.back().time);
    }
    u.go(Internet,3);shot(L"world-empty");
    auto place=[&](Str code,int seen,int live,i64 download=-1,i64 upload=-1){
        a.inc(Places,code,Connections,seen);
        if(live)a.network.live[Places][code]=live;
        if(download>=0){
            a.inc(Places,code,Measured,1);
            a.inc(Places,code,Download,download);a.inc(Places,code,Upload,upload);
        }
    };
    place(L"US",964,76,65600,80800);place(L"CN",273,12,1020000000,2520000);
    place(L"SG",84,7,20100,24800);place(L"AU",14,1,0,0);place(L"GB",3,0);
    place(L"本机回环",236,32,78100,78100);a.flush(db);
    u.go(Internet,3);shot(L"world");
    a.options.worldMap=false;shot(L"places");a.options.worldMap=true;
    place(L"CA",126,4,9000000,760000);place(L"JP",137,9,3856000,34000);
    place(L"FR",13,3);place(L"BR",38,1);place(L"DE",63,10);place(L"NL",8,2);
    place(L"IN",24,1);place(L"ZA",7,0);place(L"RU",13,0);place(L"KR",54,3);
    place(L"ES",8,2);place(L"IT",2,0);place(L"HK",40,1);place(L"NZ",14,2);
    place(L"MX",5,0);place(L"CL",2,0);place(L"SE",4,2);place(L"ID",10,0);
    a.flush(db);
    for(int p=0;p<6;++p)for(int s=0;s<int(titles[p].size());++s) {
        u.go(p,s);shot(to_wstring(p)+L"-"+to_wstring(s));
    }
    appearance(true);
    for(int p=0;p<6;++p)for(int s=0;s<int(titles[p].size());++s) {
        u.go(p,s);shot(L"dark-"+to_wstring(p)+L"-"+to_wstring(s));
    }
    appearance(false);
    u.go(Internet,3);u.world.metric=2;shot(L"world-traffic");
    u.world.metric=1;u.world.pinned=L"SG";u.world.zoom=3.25f;
    u.world.center=atlas().land.at(L"SG").label;shot(L"world-zoom");
    u.world.metric=0;u.world.reset();
    u.liveOverview=false;u.go(Overview);shot(L"history");
    u.go(Internet,2);u.chart.pin=39;shot(L"live");
    auto menuShot=[&](Str name,Command type,bool custom=false) {
        u.read(db);
        engine.png(L"build/preview/"+name+L".png",u.w,u.h,1,[&](auto rt){
            u.draw(engine,rt);
            assert(u.openDropdown(type));
            if(type==ClearData)assert(u.menu.box.bottom()<u.menu.trigger.y);
            if(type==SnapshotInterval)assert(u.menu.box.y>u.menu.trigger.bottom());
            if(custom)u.menu.choose(7);
            if(type==SelectApp){
                int row=2;
                auto it=std::find(u.menu.items.begin(),u.menu.items.end(),L"Weixin.exe");
                if(it!=u.menu.items.end())row=int(it-u.menu.items.begin());
                u.menu.reveal(row);
                auto b=u.menu.rowBox(row);
                u.mx=b.cx();u.my=b.cy();u.menu.point(u.mx,u.my);
            }
            u.draw(engine,rt);
        });
        u.menu.close();u.mx=u.my=-1;
    };
    u.go(Overview);menuShot(L"dropdown-dates",Period);
    u.custom={now-13,now};menuShot(L"dropdown-calendar",Period,true);
    u.go(Internet,3);menuShot(L"dropdown-export",ExportFile);
    appearance(true);u.go(Input,0);menuShot(L"dropdown-apps",SelectApp);
    u.go(Overview);menuShot(L"dropdown-calendar-dark",Period,true);
    appearance(false);u.go(Preferences,0);menuShot(L"dropdown-snapshots",SnapshotInterval);
    u.w=985;u.h=670;
    u.go(Preferences,2);menuShot(L"dropdown-clear",ClearData);
    u.go(Preferences,0);u.startup.task=login::Task::Active;u.adminProcess=true;
    shot(L"startup-admin");appearance(true);u.w=820;u.h=568;
    shot(L"startup-compact");u.w=1180;u.h=768;appearance(false);
    u.startup={};u.adminProcess=false;
    u.go(Input);u.keyValues=true;shot(L"compact");
    u.go(Overview);shot(L"small");
    u.go(Uptime);shot(L"small-uptime");
    u.go(Internet,3);shot(L"world-small");
    // Check nearby controls, edge clicks and isolated clicks together. These
    // synthetic positions are for the preview only and never enter the store.
    u.go(Input,1);u.w=1180;u.h=768;u.read(db);
    u.v.heat.clear();
    auto cluster=[&](float x,float y,float sx,float sy,int count){
        std::normal_distribution<float> xs(x,sx),ys(y,sy);
        for(int k=0;k<count;++k){
            int i=std::clamp(int(std::round(xs(rng))),0,gridW-1);
            int j=std::clamp(int(std::round(ys(rng))),0,gridH-1);
            ++u.v.heat[j*gridW+i];
        }
    };
    int total=int(u.v.sum.clicks());
    cluster(173.5f,61.5f,24,12,total*24/100);
    cluster(185.5f,57.5f,11.2f,1.68f,total*22/100);
    cluster(141.5f,69.5f,2.2f,5.2f,total*12/100);
    cluster(77.5f,69.5f,2.28f,4.4f,total*10/100);
    cluster(233.5f,85.5f,1.4f,1.4f,total*6/100);
    cluster(37.5f,1.5f,4.4f,1.8f,total*5/100);
    cluster(113.5f,73.5f,48,28,total*6/100);
    int remaining=total;
    for(auto& [_,n]:u.v.heat)remaining-=int(n);
    while(remaining>0){
        int n=std::min(remaining,int(rng()%41+2));
        cluster(rng()%gridW,rng()%gridH,2.16f,2.16f,n);
        remaining-=n;
    }
    u.exporting=true;
    engine.png(L"build/preview/mouse-clusters.png",u.w,u.h,1.5f,[&](auto rt){u.draw(engine,rt);});
    u.exporting=false;
    // Same app names as the reported issue. All numbers below are synthetic.
    db.clear(4);
    const Str sample[]={L"ChatGPT.exe",L"Tally.exe",L"pythonw.exe",L"Tally-1.10-previous.exe",
        L"PickerHost.exe",L"explorer.exe",L"Weixin.exe",L"GTWall.exe",L"Life115.exe"};
    const int active[]={476,224,198,162,125,94,61,31,13};
    const int running[]={2598,2056,1905,352,125,3120,2528,2067,75};
    const int keys[]={527,184,312,61,4,42,119,26,1};
    const int clicks[]={84,132,43,18,8,58,36,17,4};
    for(int i=0;i<9;++i){
        auto name=sample[i];
        a.total(Active,active[i]*1000,name);a.inc(Apps,name,Running,running[i]*1000);
        a.total(Keys,keys[i],name);a.total(Left,clicks[i],name);
        for(int k=0;k<keys[i];++k){
            auto code=k%7==0?VK_SPACE:k%29==0?VK_RETURN:k%17==0?VK_BACK:int('A'+rng()%26);
            a.inc(Keyboard,name,code,1,0);
        }
        u.icons.lookup(name,a.options);
    }
    a.total(Idle,286000);
    a.flush(db);finishIcons(u.icons);u.icons.save(db);
    u.icons.restore(db);
    std::cout<<"Icon fixture matched "<<db.loadIcons().size()<<" executable names locally.\n";
    u.w=1180;u.h=768;u.go(Uptime,2);
    shot(L"app-icons");
    u.mx=301;u.my=591;
    engine.png(L"build/preview/app-names-hover.png",u.w,u.h,1,[&](auto rt){u.draw(engine,rt);});
    u.mx=u.my=-1;
    appearance(true);shot(L"app-icons-dark");
    u.go(Input,0);u.keyValues=false;menuShot(L"app-icons-menu",SelectApp);
    appearance(false);
    std::cout<<"PASS: all pages rendered to build/preview\n";
}
int main(int argc,char** argv) {
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    try{
        checkStartupModes();
        if(argc>1&&std::string(argv[1])=="--startup-check")inspectStartup();
        else {
            verify();schedules();incremental();geography();dropdowns();appIcons();applicationNames();checkMouseHeat();checkHeatHistory();
            if(argc>1&&std::string(argv[1])=="--preview")preview();
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
    CoUninitialize();
    return 0;
}
