#pragma once
#include "collector.hpp"
#include "startup.hpp"
#include "charts.hpp"
#include "art.hpp"
#include "world.hpp"
#include "dropdown.hpp"
#include "app_icons.hpp"
#include "mouse_heat.hpp"

namespace lp {
enum Page {Overview,Input,Internet,Uptime,Preferences,Storage};
enum Setting {OptKeyboard,OptMouse,OptNetwork,OptTime,OptApp,OptKeys,OptHeat,OptCombos,OptTcp,OptEstats,
    OptTrim,OptTray,OptHidden,OptVirtual,OptMotion};
inline bool& option(Options& o,int n) {
    static bool Options::* const entries[]={
        &Options::keyboard,&Options::mouse,&Options::network,&Options::uptime,&Options::app,
        &Options::keyMap,&Options::mouseMap,&Options::shortcuts,&Options::tcp,&Options::estats,
        &Options::trimHeat,&Options::tray,&Options::startHidden,&Options::virtualNics,&Options::motion};
    return o.*entries[n];
}
inline const vector<Str> pages={L"总览",L"输入",L"网络",L"在线时长",L"设置",L"本地快照"};
inline const vector<vector<Str>> tabs={
    {},{L"键盘",L"鼠标",L"应用",L"输入历史",L"组合键"},
    {L"网卡",L"应用",L"实时",L"国家与地区",L"端口类型"},
    {L"时长概览",L"重启日历",L"应用",L"应用活动"},
    {L"常规",L"统计与隐私",L"网络与存储"},{}};
inline const vector<vector<Str>> titles={
    {L"活动总览"},{L"键盘热力图",L"鼠标热力图",L"应用输入",L"输入历史",L"常用组合键"},
    {L"网卡流量",L"应用网络",L"实时网速",L"国家与地区",L"端口类型"},
    {L"在线时长",L"重启日历",L"应用时长",L"应用活动"},
    {L"常规设置",L"统计与隐私",L"网络与存储"},{L"本地快照"}};
struct Action {
    Command cmd=NoOp;
    int arg=0;
    Str value{};
};
struct Hit {Box box;Action action;};
inline const vector<Str> clearGroups={L"输入统计和热力图",L"网络流量和连接分类",L"在线时长和开机记录",L"全部统计和快照"};
struct Item {
    Str text;
    i64 n=0;
    bool numeric=false;
    Item(Str s):text(std::move(s)){}
    Item(const wchar_t* s):text(s){}
    Item(Str s,i64 v):text(std::move(s)),n(v),numeric(true){}
    Item(i64 v):text(number(v)),n(v),numeric(true){}
};
inline Item elapsed(i64 n){return {duration(n),n};}
inline Item amount(i64 n,bool bits=false){return {bytes(n,bits),n};}
struct Row {
    vector<Item> cells;
    Action action{};
    Str appLabel{};
    // Statistics, navigation and CSV keep the process name as their stable key.
    const Str& key()const{return cells.front().text;}
    const Str& label()const{return appLabel.empty()?key():appLabel;}
};
struct Table {
    vector<Str> headers;
    vector<float> weights;
    vector<Row> rows;
    int primary=1;
    bool appIcons=false;
    void add(vector<Item> cells,Action action={}){rows.push_back({std::move(cells),action});}
    void sort(int index,bool ascending,const Str& filter) {
        if(index<0)index=primary;
        if(!filter.empty()) {
            auto term=lower(filter);
            std::erase_if(rows,[&](auto& r){
                return lower(r.key()).find(term)==Str::npos&&lower(r.appLabel).find(term)==Str::npos;
            });
        }
        if(index<0||index>=int(headers.size()))return;
        std::stable_sort(rows.begin(),rows.end(),[&](const auto& a,const auto& b) {
            if(appIcons&&index==0){
                int order=CompareStringEx(L"zh-CN",NORM_IGNORECASE|SORT_DIGITSASNUMBERS,
                    a.label().c_str(),-1,b.label().c_str(),-1,nullptr,nullptr,0);
                if(order==CSTR_LESS_THAN||order==CSTR_GREATER_THAN)return order==(ascending?CSTR_LESS_THAN:CSTR_GREATER_THAN);
            }
            auto& l=a.cells[index];auto& r=b.cells[index];
            if(l.numeric&&r.numeric)return ascending?l.n<r.n:l.n>r.n;
            return ascending?l.text<r.text:l.text>r.text;
        });
    }
};
struct UI {
    Collector a;
    AppIcons icons;
    MouseHeat mouseHeat;
    Host host;
    View v;
    float w=1180,h=780,mx=-1,my=-1;
    int page=Overview,sub=0,period=0,graph=0,calendar=monthStart(today()),liveSpan=60;
    Range custom{today()-6,today()};
    bool keyValues=false,compact=false,bits=false,onlyActive=false,ascending=false;
    login::State startup;
    bool adminProcess=false,loginPending=false;
    bool liveOverview=true,windowMotion=true,childrenOpen=true,cachedHistory=false;
    int sidebarMode=0,focus=-1; // auto, expanded, compact
    bool narrow()const {return sidebarMode==2||(sidebarMode==0&&w<1040);}
    bool motion()const {return windowMotion&&a.options.motion;}
    bool welcome()const{return page==Overview&&!a.options.consent&&v.all.empty();}
    bool exporting=false;
    Str appFilter,search,message,warning;
    int sortBy=-1,pageIndex=0,lastPage=0;
    ULONGLONG messageUntil=0;
    vector<Hit> hits;
    Chart chart;
    Dropdown menu;
    uint64_t menuVersion=0;
    void syncAppMenu(){
        if(!menu.searchable()||(menuVersion==icons.titleVersion()&&menu.labels.size()==menu.items.size()))return;
        menuVersion=icons.titleVersion();
        vector<Str> labels{menu.items.front()};
        for(size_t i=1;i<menu.items.size();++i)labels.push_back(icons.displayName(menu.items[i]));
        menu.setLabels(std::move(labels));
    }
    bool openDropdown(Command cmd){
        auto it=std::find_if(hits.begin(),hits.end(),[&](const Hit& hit){return hit.action.cmd==cmd;});
        Box anchor=it==hits.end()?Box{w-136,21,94,35}:it->box;
        switch(cmd){
        case Period:menu.begin(cmd,periods,period,anchor,w,h,custom);break;
        case ExportFile:menu.begin(cmd,{L"导出数据表格",L"保存当前页面"},-1,anchor,w,h);break;
        case ClearData:menu.begin(cmd,clearGroups,-1,anchor,w,h);break;
        case SnapshotInterval:menu.begin(cmd,snapshotLabels,snapshotIndex(a.options.snapshotHours),anchor,w,h);break;
        case SelectApp:{
            vector<Str> names={L"全部应用"};
            for(auto& [name,n]:v.apps)
                if(n[Keys]||n.clicks()||n[Pixels]||n[Wheel]||name==appFilter)names.push_back(name);
            int index=appFilter.empty()?0:int(std::find(names.begin()+1,names.end(),appFilter)-names.begin());
            if(index==int(names.size()))names.push_back(appFilter);
            menu.begin(cmd,std::move(names),index,anchor,w,h);
            icons.prime(v.apps,a.options);syncAppMenu();
            break;
        }
        default:return false;
        }
        return true;
    }
    WorldView world;
    bool mapOpen()const{return page==Internet&&sub==3&&a.options.worldMap;}
    int cachedDate=-1,cachedGroup=-2;
    uint64_t cachedVersion=0;
    Batch applied;
    Str cachedFilter;
    Str title()const{return titles.at(page).at(sub);}
    bool active()const{return a.active;}
    bool showLive()const{return page==Overview&&period==0&&a.active&&graph!=2&&liveOverview;}
    int group()const{
        if(page==Input)return sub==0?Keyboard:sub==1?Heat:sub==4?Shortcuts:-1;
        if(page==Internet)return sub==0?Nics:sub==1?TcpApps:sub==3?Places:sub==4?Ports:-1;
        return -1;
    }
    void releaseGraphics(){icons.releaseGraphics();mouseHeat.releaseGraphics();}
    void clearTable(){sortBy=-1;ascending=false;pageIndex=0;lastPage=0;search.clear();chart.reset();world.reset();mouseHeat={};}
    void go(int p,int s=0){if(page!=p)childrenOpen=true;page=p;sub=s;focus=-1;clearTable();}
    void notify(const Str& s){message=s;messageUntil=GetTickCount64()+3000;}
    Action at(float x,float y)const {
        for(auto it=hits.rbegin();it!=hits.rend();++it)if(it->box.has(x,y))return it->action;
        return {};
    }
    void read(Store& db) {
        int d=today();
        auto range=rangeOf(period,d,db.firstDay(d),custom);
        // Between commits apply only the new increments, even on year/all-time views.
        if(cachedDate!=d||cachedVersion!=db.revision()||v.range!=range||cachedGroup!=group()||cachedFilter!=appFilter||cachedHistory!=(page==Storage)) {
            cachedHistory=page==Storage;
            v=db.read(range,d,appFilter,group(),cachedHistory);applied.clear();
            cachedVersion=db.revision();cachedDate=d;cachedGroup=group();cachedFilter=appFilter;
        }
        for(const auto& [p,n]:a.batch) {
            if(p.group!=Total&&p.group!=Apps&&p.group!=group())continue;
            auto& prior=applied[p];
            if(n==prior)continue;
            if(p.group==Total)v.pending[p.field]+=n-prior;
            v.add(p.day,p.hour,p.group,p.name,p.field,n-prior,d,appFilter);
            prior=n;
        }
        if((page==Input&&sub==2)||(page==Uptime&&sub>=2)||menu.searchable())icons.prime(v.apps,a.options);
        if(page==Internet&&sub==1)icons.prime(v.tcp,a.options);
        if(a.active&&a.options.uptime) {
            if(v.boots.empty()||v.boots.front().id!=a.boot.id)v.boots.insert(v.boots.begin(),a.boot);
            else v.boots.front()=a.boot;
        }
    }
    Table table()const;
    void draw(Graphics& g,ID2D1RenderTarget* rt);
};
inline Table UI::table()const{
    Table t;
    if(page==Storage) {
        t.headers={L"保存时间",L"按键",L"点击",L"下载",L"上传",L"在线时长"};
        t.weights={2.1f,1,1,1.3f,1.3f,1.5f};t.primary=0;
        for(auto& m:v.marks)t.add({m.time,m.data[Keys],m.data.clicks(),amount(m.data[Download]),amount(m.data[Upload]),elapsed(m.data.up())});
    } else if(page==Input&&sub==4) {
        t.headers={L"组合键",L"使用次数",L"占比"};t.weights={3,1,1};i64 total=0;
        for(auto& [_,n]:v.combos)total+=n;
        for(auto& [key,n]:v.combos)t.add({shortcutName(key),n,Item(decimal(n*100./std::max<i64>(1,total))+L"%",n)});
    } else if(page==Input&&sub==2) {
        t.headers={L"应用名称",L"按键",L"点击",L"滑轮",L"组合键",L"移动距离"};
        t.weights={2.5f,1,1,1,1,1.3f};t.appIcons=true;
        for(auto& [app,d]:v.apps)if(d[Keys]+d.clicks()+d[Wheel]+d[Pixels])
            t.add({app,d[Keys],d.clicks(),d[Wheel],d[Combos],Item(distance(d[Millimeters]),d[Millimeters])},{OpenApp,0,app});
    } else if(page==Uptime&&(sub==2||sub==3)) {
        t.headers={L"应用名称",L"前台活跃",L"窗口运行",L"活跃占比",L"按键",L"点击"};
        t.weights={2.3f,1.35f,1.35f,1,1,1};t.appIcons=true;
        for(auto& [app,d]:v.apps)if(d[Running]||d[Active])
            t.add({app,elapsed(d[Active]),elapsed(d[Running]),Item(decimal(d[Active]*100./std::max<i64>(1,v.sum[Active]))+L"%",d[Active]),d[Keys],d.clicks()});
    } else if(page==Internet&&sub==0) {
        t.headers={L"网卡",L"下载",L"上传",L"总计",L"本机 IP 地址",L"当前状态"};
        t.weights={2,1.1f,1.1f,1.1f,1.8f,1};t.primary=3;
        auto all=v.adapters;
        for(auto& [k,_]:a.network.adapters)all.try_emplace(k);
        for(auto& [k,d]:all){
            auto it=a.network.adapters.find(k);
            auto* nic=it==a.network.adapters.end()?nullptr:&it->second;
            bool up=nic&&nic->online;
            if(onlyActive&&!up)continue;
            t.add({k,amount(d[Download],bits),amount(d[Upload],bits),amount(d.traffic(),bits),
                   nic&&!nic->ip.empty()?nic->ip:L"—",!nic?L"—":up?L"已连接":L"未连接"});
        }
    } else if(page==Internet&&sub==3){
        t.headers={L"地区",L"观测连接",L"当前连接",L"TCP 下载",L"TCP 上传"};
        t.weights={2.6f,1,1,1.4f,1.4f};
        PlaceDataSet data(v,a.network,search);
        for(auto& [k,d]:data.rows){
            auto& s=d.stats;
            t.add({regionLabel(k),s[Connections],d.live,s[Measured]?amount(s[Download],bits):Item(L"—",0),
                   s[Measured]?amount(s[Upload],bits):Item(L"—",0)});
        }
    } else if(page==Internet&&sub!=2){
        t.headers={sub==1?L"应用名称":L"远端端口",L"观测连接",L"当前连接",L"TCP 下载",L"TCP 上传"};
        t.weights={2.6f,1,1,1.4f,1.4f};t.appIcons=sub==1;
        auto all=sub==1?v.tcp:v.ports;
        auto live=a.network.live.find(group());
        if(live!=a.network.live.end())for(auto& [k,_]:live->second)all.try_emplace(k);
        for(auto& [k,d]:all) {
            auto now=live!=a.network.live.end()&&live->second.count(k)?live->second.at(k):0;
            t.add({k,d[Connections],i64(now),d[Measured]?amount(d[Download],bits):Item(L"—",0),
                   d[Measured]?amount(d[Upload],bits):Item(L"—",0)});
        }
    } else {
        bool time=v.range.days()==1;
        t.headers={time?L"小时":L"日期",L"按键",L"点击",L"组合键",L"滑轮",L"移动距离",L"活跃时长"};
        t.weights={1.4f,1,1,1,1,1.2f,1.4f};t.primary=0;
        for(auto& [k,d]:time?v.hours:v.days)
            t.add({time?two(k)+L":00":date(k),d[Keys],d.clicks(),d[Combos],d[Wheel],Item(distance(d[Millimeters]),d[Millimeters]),elapsed(d[Active])});
    }
    if(t.appIcons)for(auto& row:t.rows)row.appLabel=icons.displayName(row.key());
    t.sort(sortBy,ascending,page==Internet&&sub==3?Str{}:search);
    return t;
}
struct Metric {
    Str label,value,sub;
    Icon icon;
    Color color;
    int sparkIndex=-1;
    Action action{};
};
class Screen {
    Canvas& c;
    UI& u;
    View& v;
    Collector& a;
    float w,h,mx,my,phase;
    float sidebar,pad;
    const float gap=20;
    Str tip;
public:
    Screen(Canvas& cv,UI& ui):c(cv),u(ui),v(ui.v),a(ui.a),w(ui.w),h(ui.h),
         mx(ui.exporting||ui.menu.open()?-1:ui.mx),my(ui.exporting||ui.menu.open()?-1:ui.my),
         phase(u.motion()&&!u.exporting?std::clamp((GetTickCount64()-a.sampleTime)/1000.f,0.f,1.f):0),
         sidebar(ui.narrow()?68.f:std::clamp(ui.w*.173f,184.f,234.f)),pad(std::clamp((w-sidebar)*.039f,26.f,54.f)){}
    bool hit(Box b,Action act,const Str& hint={}) {
        if(act.cmd!=NoOp&&!u.exporting)u.hits.push_back({b,act});
        if(b.has(mx,my)){if(!hint.empty())tip=hint;return true;}
        return false;
    }
    void button(Box b,const Str& label,Action act,Icon icon=None,bool filled=false,bool dropdown=false,Color accent=ink) {
        bool hover=hit(b,act);
        bool expanded=dropdown&&!u.exporting&&u.menu.kind==act.cmd;
        if(act.cmd==ClearData||act.cmd==Quit)accent=red;
        else if(expanded)accent=blue;
        Color fg=filled?white:accent;
        if(filled)c.fill(b,hover?0x0059b8:primary,b.h/2);
        else {
            c.fill(b,expanded?selection:hover?mix(track,ink,.05):dark?0x353539:0xf1f1f4,b.h/2);
            if(increasedContrast)c.border(b,line,b.h/2);
        }
        float l=icon==None?5:33,r=dropdown?26:7;
        if(icon!=None)c.icon(icon,label.empty()?b.cx()-8.5f:b.x+10,b.cy()-8.5f,17,fg);
        if(dropdown)c.icon(expanded?ChevronUp:Chev,b.right()-21,b.cy()-6.5f,13,expanded?accent:muted);
        auto text=act.cmd==SelectApp?c.fitLabel(label,b.w-l-r,13.5f,500):label;
        c.text({b.x+l,b.y,b.w-l-r,b.h},text,13.5f,fg,500,icon==None?Center:Start);
    }
    void link(Box b,const Str& label,Action act) {
        bool on=hit(b,act);
        Color col=on?mix(blue,ink,.3):blue;
        c.text({b.x,b.y,b.w-17,b.h},label,13.5f,col,500,End);
        c.icon(Next,b.right()-13,b.cy()-6.5f,13,col);
    }
    void switcher(float x,float y,bool checked,Action act) {
        Box b{x,y-1,40,24};
        auto hot=hit(b.pad(-5),act);
        c.fill(b,checked?(hot?0x0061c9:0x0878ee):mix(track,ink,hot?.30:.20),12);
        c.dot(b.x+(checked?28:12),b.cy()+.9f,10.6f,0,.10f);
        c.dot(b.x+(checked?28:12),b.cy(),10,white);
    }
    void segment(Box b,const vector<Str>& labels,int selected,Command cmd) {
        c.fill(b,track,b.h*.5f);
        float unit=(b.w-6)/labels.size();
        for(int i=0;i<int(labels.size());++i) {
            Box p{b.x+3+i*unit,b.y+3,unit,b.h-6};
            bool on=hit({p.x,b.y,p.w,b.h},{cmd,i});
            if(i==selected)c.lift(p,p.h*.5f);
            else if(on)c.fill(p,mix(track,ink,.055f),p.h*.5f);
            if(increasedContrast&&i==selected)c.border(p,blue,p.h*.5f);
            c.text(p,labels[i],13,i==selected?ink:muted,i==selected?600:500,Center);
        }
    }
    void appIcon(float x,float y,const Str& name,float size=28){
        Box b{x,y,size,size};
        if(u.icons.draw(c,b,name,a.options,u.exporting))return;
        auto key=lower(name);
        if(key.ends_with(L".exe"))key.resize(key.size()-4);
        if(key==L"tally"||key==L"localpulse"||
           ((key.starts_with(L"tally-")||key.starts_with(L"localpulse-"))&&key.ends_with(L"-previous")))pulseMark(c,b);
        else {
            auto col=palette[std::hash<Str>{}(key)%palette.size()];
            c.fill(b,mix(paper,col,.16),7);
            Str first=name.substr(0,1);
            if(!first.empty())first[0]=wchar_t(std::towupper(first[0]));
            c.text({x,y-.8f,size,size},first,size*.55f,mix(col,ink,.46),600,Center);
        }
    }
    void legend(float x,float y,Color color,const Str& label){
        c.dot(x,y,4,color);c.text({x+11,y-12,96,24},label,13,muted);
    }
    void scale(float x,float y) {
        c.text({x,y,24,20},L"少",12,muted);
        for(int i=0;i<7;++i)c.fill({x+21+i*18,y+4,16,12},heatColor(i/6.),2);
        c.text({x+151,y,30,20},L"多",12,muted);
    }
    void appText(Box area,const Str& name,const Str& process,bool hover,float size=13.5f){
        auto label=c.fitLabel(name,area.w,size,500);
        c.text(area,label,size,ink,500);
        if(!hover||process==name)return;
        float offset=c.width(name,size,500)+10,width=c.width(process,12,450)+16;
        if(offset+width>area.w){
            tip=label!=name?name+L"  ·  "+process:process;
            return;
        }
        Box tag{area.x+offset,area.cy()-10.5f,width,21};
        c.fill(tag,mix(paper,blue,.105),6);
        c.text(tag,process,12,blue,450,Center);
    }
    void filterBox(Box b) {
        button(b,u.appFilter.empty()?L"全部应用":u.icons.displayName(u.appFilter),{SelectApp,-1},Filter,false,true);
        if(!u.appFilter.empty())hit(b,{},u.appFilter);
    }
    void empty(Box b,const Str& label,const Str& hint,Icon ic=ChartIcon) {
        if(b.h>92){c.fill({b.cx()-20,b.cy()-48,40,40},ice,12);c.icon(ic,b.cx()-11,b.cy()-39,22,blue);}
        c.text({b.x,b.cy()-6,b.w,28},label,15,ink,600,Center);
        c.text({b.x,b.cy()+22,b.w,24},hint,12.5f,muted,400,Center);
    }
    void table(Box b,const Str& heading,const Str& note={},bool search=true);
    void metrics(Box b,const vector<Metric>& values);
    void graph(Box b,const Series& series);
    void navigation();
    void footer();
    void overview(Box b);
    void welcome(Box b);
    void input(Box b);
    void keyboard(Box b);
    void mouse(Box b);
    void internet(Box b);
    void worldMap(Box b);
    void placeMode(Box b);
    void uptime(Box b);
    void settings(Box b);
    void storage(Box b);
    void paint();
};

inline void Screen::navigation() {
    bool narrow=u.narrow();
    c.blend({0,0,sidebar,h},rail,dark?0x24252a:0xeff1f6,0,true);
    c.rule(sidebar-.5f,0,sidebar-.5f,h,line);
    pulseMark(c,{narrow?sidebar/2-16:21,23,32,32});
    if(!narrow)c.text({64,15,sidebar-69,46},productName,22,ink,650);
    constexpr Icon icons[]={Panel,Kbd,Net,Clock,Settings,Archive};
    float top=83;
    float unit=h<716?38:42;
    for(int section=0;section<2;++section) {
        if(!narrow)c.text({24,top,sidebar-46,22},section==0?L"统计":L"管理",12.5f,muted,500);
        else c.rule(20,top+10,sidebar-20,top+10,line);
        top+=28;
        for(int k=0;k<(section?2:4);++k){
            int i=section?(k==0?Storage:Preferences):k;
            bool chosen=u.page==i;
            Box b{12,top,sidebar-24,unit-4};
            bool on=hit(b,{OpenPage,i},narrow?pages[i]:L"");
            bool expanded=chosen&&!narrow&&u.childrenOpen&&!tabs[i].empty();
            if(chosen&&!expanded)c.fill(b,selection,10);
            else if(on)c.fill(b,mix(rail,ink,.06),10);
            c.icon(icons[i],narrow?b.cx()-10:b.x+12,b.cy()-10,20,chosen?blue:muted);
            if(!narrow){
                c.text({b.x+43,b.y,b.w-59,b.h},pages[i],15,chosen?blue:ink,chosen?600:450);
                if(chosen&&!tabs[i].empty())c.icon(expanded?Chev:Next,b.right()-25,b.cy()-7,14,muted);
            }
            top+=unit;
            if(expanded){
                float sh=h<716?32:35;
                for(int j=0;j<int(tabs[i].size());++j) {
                    Box child{b.x+24,top,b.w-24,sh-2};
                    bool over=hit(child,{Subpage,j});
                    if(u.sub==j)c.fill(child,selection,9);
                    else if(over)c.fill(child,mix(rail,ink,.06),9);
                    c.text({child.x+19,child.y,child.w-25,child.h},tabs[i][j],14,u.sub==j?blue:ink,u.sub==j?600:400);
                    top+=sh;
                }
                top+=5;
            }
        }
        top+=22;
    }
    float x=sidebar+pad;
    Box fold{x-7,20,35,36};
    if(hit(fold,{ToggleSidebar},narrow?L"展开侧栏":L"收起侧栏"))c.fill(fold,track,9);
    c.icon(Split,x,27,21,muted);
    c.text({x+39,12,233,51},u.title(),25,ink,640);
    if(u.welcome())return;
    float end=w-pad;
    if(u.page!=Preferences){
        button({end-94,21,94,35},L"导出",{ExportFile,-1},Export,false,true);
        end-=106;
        if(u.page==Storage) {
            button({end-115,21,115,35},L"创建备份",{Backup},Archive);
            button({end-244,21,117,35},L"打开目录",{FolderOpen},Folder);
        } else {
            Box snap{end-38,20,38,37};
            bool hot=hit(snap,{Snapshot},L"保存本地快照    Ctrl + S");
            c.fill(snap,hot?mix(track,ink,.055f):track,18.5f);
            c.icon(Save,snap.cx()-9,snap.cy()-9,18,ink);
            end-=53;
            bool dates=!(u.page==Internet&&u.sub==2)&&!(u.page==Uptime&&u.sub==1);
            if(dates) {
                auto d=systemDay(v.range.a);
                Str label=periods[u.period];
                if(u.period<2)label+=L"   "+to_wstring(d.wMonth)+L"月"+to_wstring(d.wDay)+L"日";
                else if(u.period==7)label=date(v.range.a)+L" – "+date(v.range.b);
                float size=std::clamp(c.width(label,13.5f,500)+71.f,116.f,284.f);
                Box b{end-size,21,size,35};
                button(b,label,{Period,-1},Calendar,false,true);
                if(b.has(mx,my))tip=date(v.range.a)+(v.range.days()==1?Str{}:L"  –  "+date(v.range.b));
            }
        }
    }
    if((narrow||!u.childrenOpen)&&!tabs[u.page].empty())segment({x,77,std::min(565.f,w-x-pad),35},tabs[u.page],u.sub,Subpage);
}
inline void Screen::footer() {
    bool narrow=u.narrow();
    float y=h-90;
    c.rule(19,y,sidebar-19,y,line);
    if(u.welcome()) {
        c.icon(Lock,narrow?sidebar/2-9:24,y+34,18,muted);
        if(!narrow)c.text({52,y+20,sidebar-66,46},L"仅保存在本机",13,muted,500);
        return;
    }
    Box b{12,y+13,sidebar-24,62};
    bool hot=hit(b,{Toggle},a.active?L"暂停所有统计":L"开始本机统计");
    if(hot)c.fill(b,mix(rail,ink,.05),12);
    if(!narrow) {
        c.dot(b.x+17,b.cy()-10,4.1f,a.active?0x21b472:subtle);
        c.text({b.x+30,b.cy()-23,b.w-72,25},a.active?L"统计中":a.options.consent?L"已暂停":L"开始统计",14,ink,550);
        c.text({b.x+14,b.cy()+3,b.w-55,24},L"仅存本机",12.5f,muted);
    }
    float cx=narrow?b.cx():b.right()-23;
    c.dot(cx,b.cy(),15,hot?selection:dark?0x424247:white);
    c.icon(a.active?Pause:Play,cx-8,b.cy()-8,16,a.active?ink:blue);
    Str warning=u.warning;
    if(warning.empty()&&a.rawFailed)warning=L"输入设备注册失败，请暂停后重试。";
    if(warning.empty()&&a.network.failed)warning=L"暂时无法获取网卡计数器。";
    if(!warning.empty()) {
        Box r{sidebar+pad,h-55,w-sidebar-pad*2,40};
        c.fill(r,mix(paper,red,.09),10);
        c.text(r,warning,13.5f,red,500,Center);
    }
}
inline void Screen::paint() {
    if(!u.exporting)u.hits.clear();
    c.rt->Clear(D2D1::ColorF(bg));
    navigation();
    float y=((u.narrow()||!u.childrenOpen)&&!tabs[u.page].empty()?127.f:85.f);
    Box b{sidebar+pad,y,w-sidebar-2*pad,h-y-25};
    if(!u.warning.empty()||a.rawFailed||a.network.failed)b.h-=41;
    if(u.welcome())welcome(b);
    else switch(u.page){
    case Overview:overview(b);break;
    case Input:input(b);break;
    case Internet:internet(b);break;
    case Uptime:uptime(b);break;
    case Preferences:settings(b);break;
    case Storage:storage(b);break;
    }
    footer();
    if(!u.exporting&&u.menu.open()){
        u.syncAppMenu();
        auto& m=u.menu;
        m.draw(c,true,[&](float x,float y,int id){appIcon(x,y,m.items[id],20);});
        if(m.searchable()&&m.hot>=0&&!m.drag&&m.at(u.mx,u.my)==m.hot){
            int id=m.rows.at(m.hot);
            if(id>0){
                auto text=m.items[id];
                float width=std::clamp(c.width(text,13)+24,78.f,w/2-32);
                float x=m.box.x>width+20?m.box.x-width-9:m.box.right()+9;
                Box tag{std::min(x,w-width-9),m.rowBox(m.hot).cy()-15,width,30};
                c.fill(tag,dark?0x48484au:navy,9);
                c.text(tag,c.fitLabel(text,width-12,13),13,white,450,Center);
            }
        }
        return;
    }
    if(!u.exporting&&u.focus>=0&&u.focus<int(u.hits.size())) {
        auto b=u.hits[u.focus].box;
        c.border(b.pad(-2),blue,9,2.25f);
    }
    if(!u.exporting&&!tip.empty()) {
        float width=std::clamp(c.width(tip,13)+25,90.f,525.f);
        Box r{std::min(w-width-10,mx+11),my>h-68?my-43:my+19,width,33};
        c.fill(r,navy,8);c.text(r.pad(4),tip,13,white,450,Center);
    }
    if(!u.exporting&&GetTickCount64()<u.messageUntil){
        float width=std::clamp(c.width(u.message,14,500)+49,195.f,w-50);
        Box r{(w+sidebar-width)/2,h-79,width,43};
        c.fill(r,navy,21);c.text(r,u.message,14,white,500,Center);
    }
}
inline void UI::draw(Graphics& g,ID2D1RenderTarget* rt) {
    Canvas c(g,rt);Screen s(c,*this);s.paint();
}
} // namespace lp
