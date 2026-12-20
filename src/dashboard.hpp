#pragma once
#include "ui.hpp"
namespace lp {
inline void Screen::metrics(Box b,const vector<Metric>& values) {
    int n=int(values.size());
    float width=(b.w+18)/n;
    for(int i=0;i<n;++i){
        auto& m=values[i];
        Box r{b.x+i*width,b.y,width-18,b.h};
        bool hover=hit(r,m.action);
        if(i)c.rule(r.x-13,b.y+14,r.x-13,b.bottom()-17,line);
        float x=r.x+(i?9:0);
        float room=r.right()-x-3;
        float y=b.cy()-44;
        bool enabled=m.action.cmd!=NoOp;
        if(hover&&enabled)c.fill({r.x-4,r.y+3,r.w+6,r.h-6},grouped,11);
        c.icon(m.icon,x,y+1,18,hover&&enabled?blue:muted);
        c.text({x+25,y-1,room-25,22},m.label,14,muted,500);
        if(hover&&enabled)c.icon(Next,r.right()-20,y+3,14,blue);
        float size=std::clamp(width*.151f,28.f,36.f);
        // Numbers share a baseline. Time units retain the smaller caption style
        // so a Chinese hour/minute pair has the same weight as a byte count.
        std::wistringstream words(m.value);
        vector<Str> parts;
        for(Str word;words>>word;)parts.push_back(word);
        auto length=[&](){
            float used=0;
            for(size_t j=0;j<parts.size();++j)
                used+=c.width(parts[j],j%2?16:size,j%2?500:600)+(j==0?0:(j%2?5:8));
            return used;
        };
        while(size>18&&length()>room)size-=1;
        float pos=x-1;
        for(size_t j=0;j<parts.size();++j){
            bool unit=j%2;
            if(j)pos+=unit?5.f:8.f;
            float width=c.width(parts[j],unit?16:size,unit?500:600);
            c.text({pos,y+18+(unit?(size-16)*.35f:0.f),width+4,47},parts[j],
                   unit?16:size,unit?muted:ink,unit?500:600);
            pos+=width;
        }
        c.text({x,y+65,room,23},m.sub,13,muted);
        if(hover&&c.width(m.sub,13)>room)tip=m.sub;
    }
}
inline void Screen::table(Box b,const Str& heading,const Str& note,bool search) {
    bool places=u.page==Internet&&u.sub==3;
    if(!places)c.rule(b.x,b.y,b.right(),b.y,line);
    auto t=u.table();
    float x=b.x+9,y=b.y+(places?0:63);
    if(!places)c.text({x,b.y,b.w-351,58},heading,16,ink,600);
    if(u.page==Internet&&u.sub==0) {
        c.text({b.right()-330,b.y,126,58},L"仅显示活跃网卡",13,muted);
        switcher(b.right()-213,b.y+18,u.onlyActive,{ActiveOnly});
        segment({b.right()-156,b.y+13,136,32},{L"字节",L"比特"},u.bits,Bits);
    } else if(u.page==Input&&u.sub==4)filterBox({b.right()-228,b.y+13,208,32});
    else if(search&&!places){
        if(!u.search.empty())button({b.right()-297,b.y+13,69,32},L"清除",{RemoveFilter});
        button({b.right()-219,b.y+13,199,32},u.search.empty()?L"筛选名称":u.search,{Find},Search);
    } else if(!places)c.text({b.right()-250,b.y,228,58},L"共 "+number(t.rows.size())+L" 条",13,muted,400,End);
    c.fill({b.x+1,y,b.w-2,38},grouped,8);
    float sum=0;
    for(auto k:t.weights)sum+=k;
    int sortBy=u.sortBy<0?t.primary:u.sortBy;
    auto align=[&](int col){
        if(col==0)return Start;
        if(u.page==Internet&&u.sub==0&&col==4)return Center;
        return End;
    };
    auto columns=[&](auto draw){
        float start=x;
        for(int i=0;i<int(t.headers.size());++i) {
            float width=(b.w-18)*t.weights.at(i)/sum;
            draw(i,start,width);start+=width;
        }
    };
    columns([&](int i,float l,float width){
        Box r{l,y,width,38};
        bool on=hit(r,{Sort,i});
        c.text({l,y,width-5,38},t.headers[i]+(sortBy==i?(u.ascending?L"  ↑":L"  ↓"):L""),
            13,(on||sortBy==i)?blue:muted,500,align(i));
    });
    y+=38;
    float avail=b.bottom()-y-47;
    int count=std::max(1,int(avail/40.f));
    u.lastPage=std::max(0,(int(t.rows.size())-1)/count);
    u.pageIndex=std::clamp(u.pageIndex,0,u.lastPage);
    int start=u.pageIndex*count,end=std::min(int(t.rows.size()),start+count);
    float height=std::min(53.f,avail/count);
    if(t.rows.empty())empty({x,y,b.w-40,avail},u.search.empty()?L"暂无记录":L"没有匹配项",
        u.search.empty()?(a.active?L"可切换日期范围或检查统计设置":L"开始统计后可在这里查看数据"):L"请更改或清除筛选条件",AppsIcon);
    for(int k=start;k<end;++k){
        auto& item=t.rows[k];
        Box row{b.x+1,y,b.w-2,height};
        bool hovered=hit(row,item.action);
        if(hovered)c.fill(row,ice,7);
        columns([&](int i,float l,float width){
            if(i==0&&t.appIcons){
                appIcon(l,row.cy()-13,item.key(),26);
                appText({l+36,y,width-44,height},item.label(),item.key(),hovered);
                return;
            }
            Box area{l,y,width-8,height};
            auto& value=item.cells.at(i).text;
            Color fg=ink;
            if(u.page==Internet&&u.sub==0&&i==5&&value==L"已连接")fg=teal;
            c.text(area,value,13.5f,fg,i==0?500:400,align(i));
            if(area.has(mx,my)&&(value.size()*10.f>area.w||item.action.cmd!=NoOp))tip=value+(item.action.cmd==OpenApp?L"  ·  查看键盘热力图":L"");
        });
        y+=height;
        c.rule(x,y,b.right()-9,y,line,.7f);
    }
    float foot=b.bottom()-46;
    c.text({x,foot,b.w-(u.lastPage?200:22),46},note,12.5f,muted);
    if(u.lastPage>0) {
        float endX=b.right()-20;
        if(u.pageIndex>0)button({endX-158,foot+8,36,30},L"",{StepPage,-1},Prev);
        c.text({endX-122,foot,86,46},to_wstring(u.pageIndex+1)+L" / "+to_wstring(u.lastPage+1),13,muted,500,Center);
        if(u.pageIndex<u.lastPage)button({endX-36,foot+8,36,30},L"",{StepPage,1},Next);
    }
}
inline void Screen::graph(Box b,const Series& s) {
    u.chart.draw(c,b,s,mx,my,phase,u.motion()&&!u.exporting);
    hit(u.chart.plot,{ChartClick});
}
inline void Screen::welcome(Box b) {
    float y=b.cy()-8;
    float artHeight=std::clamp(b.h*.35f,165.f,274.f);
    pulseRibbon(c,{b.x+b.w*.07f,y-artHeight+4,b.w*.86f,artHeight});
    c.text({b.x,y+34,b.w,51},L"了解你的电脑使用习惯",31,ink,650,Center);
    c.text({b.x,y+95,b.w,28},L"查看按键和点击分布，了解网络流量与应用使用时间。",15.5f,muted,400,Center);
    c.text({b.x,y+123,b.w,28},L"统计只保存在这台电脑上，不记录输入内容。",15.5f,muted,400,Center);
    Box start{b.cx()-85,y+177,170,44};
    c.fill(start,hit(start,{Toggle})?0x005bb8:primary,22);
    c.text(start,L"开始统计",16,white,550,Center);
    Box settings{b.cx()-80,y+232,160,33};
    bool over=hit(settings,{Subpage,1,L"privacy"});
    c.text(settings,L"选择统计项目",14,over?ink:blue,500,Center);
}
inline void Screen::overview(Box b) {
    auto& s=v.sum;
    float mh=std::clamp(b.h*.185f,106.f,134.f);
    metrics({b.x,b.y,b.w,mh},{
        {L"按键",number(s[Keys]),L"组合键  "+number(s[Combos])+L" 次",Kbd,blue,Keys,{OpenPage,Input}},
        {L"鼠标点击",number(s.clicks()),L"滚轮  "+number(s[Wheel])+L" 格   ·   "+distance(s[Millimeters]),Mouse,violet,100,{OpenApp,1}},
        {L"网络流量",bytes(s.traffic()),L"↓ "+bytes(s[Download])+L"    ↑ "+bytes(s[Upload]),Net,teal,101,{OpenPage,Internet}},
        {L"在线时长",duration(s.up()),L"活跃  "+duration(s[Active]),Clock,orange,102,{OpenPage,Uptime}}
    });
    float tail=std::clamp(b.h*.345f,188.f,273.f);
    Box main{b.x,b.y+mh+15,b.w,b.h-mh-tail-28};
    float y=main.y;
    c.rule(b.x,y-7,b.right(),y-7,line);
    c.text({b.x,y+6,119,41},u.showLive()?L"实时趋势":L"活动趋势",18,ink,600);
    if(a.active&&u.period==0&&u.graph!=2)
        segment({b.x+101,y+11,150,32},{L"近 1 分钟",L"按小时"},u.liveOverview?0:1,GraphLive);
    segment({b.right()-213,y+11,213,32},{L"输入",L"网络",L"时长"},u.graph,SelectGraph);
    auto data=history(v,u.graph);
    if(u.showLive()){
        data.live=true;
        data.points.assign(60,{L"无记录",0,0,false});
        if(u.graph==1){
            data.units=Units::BytesSec;
            int i=59;
            for(auto it=a.network.speeds.rbegin();it!=a.network.speeds.rend()&&i>=0;++it)
                data.points[i--]={it->time,double(it->down),double(it->up)};
        } else {
            for(int k=0;k<60&&k<int(a.recent.size());++k){
                auto index=a.recent.size()-1-k;
                auto& tick=a.recent[index];
                data.points[59-k]={a.recentLabels[index],double(tick[Keys]),double(tick.clicks())};
            }
        }
    }
    legend(b.x+5,y+62,data.first,data.a);
    legend(b.x+84,y+62,data.second,data.b);
    if(u.chart.span||u.chart.pin>=0)link({main.right()-165,y+47,165,30},L"恢复全图",{ResetChart});
    else if(!u.showLive())c.text({main.right()-245,y+47,245,30},v.range.days()==1?L"按小时汇总":L"按日期汇总",13,muted,400,End);
    graph({main.x,y+78,main.w,main.h-82},data);
    y=b.bottom()-tail;
    c.rule(b.x,y,b.right(),y,line);
    float split=b.x+b.w*.535f;
    Box list{b.x,y,split-b.x-31,tail};
    Box device{split+31,y,b.right()-split-31,tail};
    c.rule(split,y+25,split,b.bottom()-2,line);
    c.text({list.x,y+11,178,37},L"应用活跃排行",17,ink,600);
    link({list.right()-111,y+14,111,33},L"查看全部",{OpenApp,2,L"uptime"});
    vector<std::pair<Str,i64>> top;
    for(auto& [name,n]:v.apps)if(n[Active])top.emplace_back(name,n[Active]);
    std::sort(top.begin(),top.end(),[](auto& l,auto& r){return l.second>r.second;});
    if(top.empty()) {
        empty({list.x,y+45,list.w,tail-45},L"暂无应用活动",L"按前台活跃时间排列",AppsIcon);
    } else {
        int count=std::min({5,int(top.size()),std::max(1,int((tail-48)/42))});
        float height=std::min(55.f,(tail-50)/count);
        for(int i=0;i<count;++i){
            float yy=y+50+height*i;
            auto& [name,ms]=top[i];
            bool hover=hit({list.x-7,yy,list.w+14,height},{OpenApp,0,name});
            if(hover)
                c.fill({list.x-7,yy,list.w+14,height},grouped,9);
            appIcon(list.x,yy+height/2-14,name);
            float x=list.x+41,y0=yy+height/2-18;
            appText({x,y0,list.w-158,23},u.icons.displayName(name),name,hover,14);
            c.text({list.right()-132,y0,132,23},duration(ms),13.5f,muted,400,End);
            c.fill({x,y0+28,list.w-41,4},track,2);
            c.fill({x,y0+28,(list.w-41)*ms/top.front().second,4},plotBlue,2);
        }
    }
    auto& host=u.host;
    c.text({device.x,y+11,125,37},L"这台电脑",17,ink,600);
    c.text({device.x+125,y+13,device.w-125,35},L"已开机  "+duration(host.uptime),13,muted,400,End);
    float size=tail>215?82:65;
    float pos=y+54;
    desktopGlyph(c,{device.x,pos,size,size*.75f});
    c.text({device.x+size+16,pos+size*.375f-27,device.w-size-16,26},host.name,15,ink,600);
    c.text({device.x+size+16,pos+size*.375f,device.w-size-16,24},host.os,13,muted);
    float row=std::clamp((tail-63-size*.75f)/3,23.f,37.f);
    Str labels[]={L"处理器",L"内存",L"显卡"};
    Str vals[]={host.cpu,decimal((host.total-host.free)/1073741824.)+L" GB  /  "+decimal(host.total/1073741824.)+L" GB",host.gpu};
    pos+=size*.75f+10;
    for(int i=0;i<3;++i) {
        c.text({device.x,pos,60,row},labels[i],13,muted);
        c.text({device.x+60,pos,device.w-60,row},vals[i].empty()?L"—":vals[i],13.5f,ink,450,End);
        if(c.width(vals[i],13.5f,450)>device.w-60)hit({device.x,pos,device.w,row},{},vals[i]);
        pos+=row;
    }
}
} // namespace lp
