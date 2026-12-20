#pragma once
#include "ui.hpp"
#include "world_page.hpp"
namespace lp {
inline void Screen::internet(Box b){
    if(u.sub==3){
        placeMode(b);
        if(u.mapOpen()){worldMap(b);return;}
        b.y+=49;b.h-=49;
    }
    auto& net=a.network;
    auto& s=v.sum;
    auto latest=net.speeds.empty()?Rate{}:net.speeds.back();
    int active=0;
    for(auto& [_,nic]:net.adapters)if(nic.online)++active;
    float mh=std::clamp(b.h*.2f,100.f,118.f);
    if(u.sub==2) {
        i64 peakD=0,peakU=0;
        Series stream{L"下载",L"上传",plotBlue,teal,u.bits?Units::BitsSec:Units::BytesSec,{},true};
        stream.points.resize(u.liveSpan,{L"无记录",0,0,false});
        int i=u.liveSpan-1;
        for(auto it=net.speeds.rbegin();it!=net.speeds.rend()&&i>=0;++it,--i){
            peakD=std::max(peakD,it->down);peakU=std::max(peakU,it->up);
            stream.points[i]={it->time,double(it->down),double(it->up)};
        }
        metrics({b.x,b.y,b.w,mh},{
            {L"下载速度",bytes(latest.down,u.bits)+L"/s",L"峰值  "+bytes(peakD,u.bits)+L"/s",ArrowDown,stream.first},
            {L"上传速度",bytes(latest.up,u.bits)+L"/s",L"峰值  "+bytes(peakU,u.bits)+L"/s",ArrowUp,stream.second},
            {L"今日下载",bytes(v.now[Download],u.bits),L"昨天  "+bytes(v.yesterday[Download],u.bits),Net,violet},
            {L"今日上传",bytes(v.now[Upload],u.bits),L"昨天  "+bytes(v.yesterday[Upload],u.bits),Wifi,orange}});
        b.y+=mh+gap;b.h-=mh+gap;
        c.rule(b.x,b.y,b.right(),b.y,line);
        legend(b.x+5,b.y+30,stream.first,L"下载");
        legend(b.x+95,b.y+30,stream.second,L"上传");
        if(u.chart.pin>=0||u.chart.span)link({b.x+185,b.y+10,112,40},L"回到实时",{ResetChart});
        segment({b.right()-374,b.y+14,211,32},{L"30 秒",L"60 秒",L"120 秒"},u.liveSpan==30?0:u.liveSpan==60?1:2,Span);
        segment({b.right()-145,b.y+14,144,32},{L"字节/秒",L"比特/秒"},u.bits,Bits);
        graph({b.x,b.y+70,b.w,b.h-123},stream);
        c.text({b.x,b.bottom()-44,b.w-42,39},
            a.active&&a.options.network?L"滚轮缩放，Shift + 滚轮平移。单击固定读数，双击恢复实时视图。":L"开启网络统计后可查看实时速度。",13,muted);
        return;
    }
    metrics({b.x,b.y,b.w,mh},{
        {L"下载流量",bytes(s[Download],u.bits),L"今天  "+bytes(v.now[Download],u.bits),ArrowDown,blue},
        {L"上传流量",bytes(s[Upload],u.bits),L"今天  "+bytes(v.now[Upload],u.bits),ArrowUp,teal},
        {L"累计流量",bytes(v.all.traffic(),u.bits),L"昨天  "+bytes(v.yesterday.traffic(),u.bits),Archive,violet},
        {L"已连接网卡",to_wstring(active),L"↓ "+bytes(latest.down,u.bits)+L"/s     ↑ "+bytes(latest.up,u.bits)+L"/s",Net,orange,-1,{Subpage,2}}});
    b.y+=mh+gap;b.h-=mh+gap;
    if(u.sub==0) {
        table(b,L"网络适配器",a.options.virtualNics?L"包含虚拟网卡，转发流量可能重复计入。":L"采用网卡计数器增量。默认优先物理网卡，IP 地址仅在当前窗口显示。",false);
        return;
    }
    Str note;
    if(!a.options.tcp)note=L"连接统计已关闭，可在设置的“网络与存储”中开启。";
    else if(u.sub==1&&!a.options.app)note=L"应用统计已关闭，可在设置中开启。";
    else if(net.denied)note=L"Windows 拒绝启用 TCP 扩展计数器。连接数量仍可查看。";
    else if(u.sub==3)note=L"按离线 IPv4 / IPv6 地址库估算，地区可能与实际位置不同。流量列仅包含可测的 TCP 连接。";
    else if(!a.options.estats)note=L"每 3 秒采样已建立的 TCP 连接。流量列需要在设置中启用 TCP 扩展统计。";
    else note=L"每 3 秒采样已建立的 TCP 连接，不含 UDP。短连接可能遗漏，未获得字节数时显示横线。";
    table(b,u.sub==1?L"TCP 连接 · 应用":u.sub==3?L"TCP 连接 · 离线地区分类":L"TCP 连接 · 远端端口",note);
}
inline void Screen::uptime(Box b) {
    auto& s=v.sum;
    auto& all=v.all;
    float mh=std::clamp(b.h*.185f,98.f,115.f);
    if(u.sub==1) {
        int begin=u.calendar,end=monthStart(begin,1);
        auto d=systemDay(begin);
        Box cal{b.x,b.y,b.w*.595f,b.h},list{cal.right()+gap,b.y,b.right()-cal.right()-gap,b.h};
        c.card(cal);c.card(list);
        c.text({cal.x+21,cal.y+4,237,50},to_wstring(d.wYear)+L" 年 "+to_wstring(d.wMonth)+L" 月",18,ink,600);
        button({cal.right()-171,cal.y+14,34,30},L"",{ChangeMonth,-1},Prev);
        button({cal.right()-130,cal.y+14,69,30},L"本月",{ChangeMonth,0});
        button({cal.right()-54,cal.y+14,34,30},L"",{ChangeMonth,1},Next);
        float cw=(cal.w-36)/7,ch=(cal.h-136)/6;
        for(int i=0;i<7;++i)c.text({cal.x+18+cw*i,cal.y+61,cw,29},Str(L"周")+L"一二三四五六日"[i],13,muted,500,Center);
        map<int,int> counts;
        vector<Boot> boots;
        for(auto& boot:v.boots)if(boot.day>=begin&&boot.day<end){counts[boot.day]++;boots.push_back(boot);}
        for(int i=begin;i<end;++i) {
            int pos=i-begin+weekday(begin);
            Box day{cal.x+18+cw*(pos%7),cal.y+95+ch*(pos/7),cw,ch};
            day=day.pad(3);
            int n=counts[i];
            c.fill(day,n?mix(selection,primary,std::min(.8,n*.19)):track,7);
            if(i==today())c.border(day,blue,7,1.6f);
            c.text(day,to_wstring(i-begin+1),15,n?bestInk(mix(selection,primary,std::min(.8,n*.19))):ink,n?600:400,Center);
            if(n)c.dot(day.right()-10,day.y+10,3,n>=3?white:blue);
            hit(day,{},date(i)+L"   ·   "+to_wstring(n)+L" 次开机");
        }
        c.text({cal.x+21,cal.bottom()-38,cal.w-42,32},L"有色方格表示检测到系统启动，边框标记今天。",12.5f,muted);
        c.text({list.x+20,b.y+4,list.w-40,50},L"本月开机记录   ·   "+to_wstring(boots.size())+L" 次",16,ink,600);
        c.text({list.x+20,b.y+55,list.w-40,32},L"开机时间",13,muted);
        c.text({list.x+20,b.y+55,list.w-40,32},L"最长已观测时长",13,muted,400,End);
        int count=std::max(1,int((list.h-158)/43));
        u.lastPage=std::max(0,(int(boots.size())-1)/count);u.pageIndex=std::clamp(u.pageIndex,0,u.lastPage);
        for(int i=u.pageIndex*count;i<std::min(int(boots.size()),(u.pageIndex+1)*count);++i) {
            float y=list.y+90+43*(i%count);
            c.rule(list.x+20,y,list.right()-20,y);
            c.text({list.x+20,y,list.w-186,43},boots[i].time,13.5f);
            c.text({list.right()-160,y,140,43},duration(boots[i].longest),13.5f,blue,600,End);
        }
        if(boots.empty())empty(list,L"当月暂无开机记录",L"仅包含统计期间观测到的开机",Calendar);
        if(u.lastPage)c.text({list.x+20,list.bottom()-70,list.w-40,30},L"滚轮翻页    "+to_wstring(u.pageIndex+1)+L" / "+to_wstring(u.lastPage+1),13,muted);
        c.text({list.x+20,list.bottom()-44,list.w-40,34},L"启动时间由系统运行时长推算，包含睡眠。",12.5f,muted);
        return;
    }
    metrics({b.x,b.y,b.w,mh},{
        {L"在线时长",duration(s.up()),L"当前开机  "+duration(u.host.uptime),Clock,blue},
        {L"活跃时长",duration(s[Active]),L"占比  "+decimal(100.*s[Active]/std::max<i64>(1,s.up()))+L"%",Bolt,teal},
        {L"空闲时长",duration(s[Idle]),to_wstring(a.options.idleMinutes)+L" 分钟无操作计为空闲",Pause,orange},
        {L"累计在线",duration(all.up()),L"检测到  "+to_wstring(v.boots.size())+L" 次开机",Calendar,violet,-1,{Subpage,1}}});
    b.y+=mh+gap;b.h-=mh+gap;
    if(u.sub==2){
        table(b,L"应用使用时间",L"前台活跃时间剔除空闲，窗口运行时间包含在后台或最小化的窗口。");
    } else if(u.sub==3) {
        auto t=u.table();
        c.rule(b.x,b.y,b.right(),b.y,line);
        c.text({b.x+20,b.y,220,55},L"前台活跃分布",16,ink,600);
        c.text({b.right()-296,b.y,276,55},L"排名前 5 的应用与其他应用",13,muted,400,End);
        if(t.rows.empty()){empty(b,L"暂无应用活动",L"请启用应用统计和在线时长",AppsIcon);return;}
        bool hour=v.range.days()==1;
        int n=hour?24:v.range.days(),bucket=std::max(1,(n+59)/60);
        int cols=(n+bucket-1)/bucket;
        Box r{b.x+85,b.y+67,b.w-118,b.h-169};
        int m=std::min(int(t.rows.size()),5);
        double top=0;
        vector<std::array<i64,6>> data(cols);
        for(int k=0;k<int(t.rows.size());++k){
            auto found=v.activity.find(t.rows[k].key());
            if(found==v.activity.end())continue;
            for(auto& [key,val]:found->second)data.at((key-(hour?0:v.range.a))/bucket)[std::min(k,5)]+=val[Active];
        }
        for(auto& row:data){i64 total=0;for(auto x:row)total+=x;top=std::max(top,double(total));}
        top=ceilingOf(top,Units::Time);
        for(int i=0;i<5;++i){
            c.rule(r.x,r.y+r.h*i/4,r.right(),r.y+r.h*i/4,line);
            c.text({b.x+8,r.y+r.h*i/4-11,67,22},measure(top*(4-i)/4,Units::Time,true),12,muted,400,End);
        }
        float cw=r.w/cols;
        for(int i=0;i<cols;++i){
            float x=r.x+i*cw,y=r.bottom();
            float width=std::min(64.f,cw*.68f);
            auto label=hour?two(i)+L":00":date(v.range.a+i*bucket,true);
            for(int j=0;j<6;++j){
                float height=float(r.h*data[i][j]/std::max(1.,top));
                Box bar{x+(cw-width)/2,y-height,width,height};
                if(height>0){
                    c.fill(bar,palette[j],std::min(3.f,height/3));
                    if(bar.has(mx,my)){
                        auto name=j==5?Str(L"其他"):t.rows.at(j).label()+L"  ·  "+t.rows.at(j).key();
                        tip=label+L"   "+name+L"   "+duration(data[i][j]);
                    }
                }
                y-=height;
            }
            if(i%std::max(1,int(std::ceil(59/cw)))==0)c.text({x+cw/2-32,r.bottom()+7,64,24},label,12,muted,400,Center);
        }
        for(int j=0;j<m+(t.rows.size()>5);++j) {
            float width=r.w/6,x=r.x+j*width;
            c.dot(x+5,b.bottom()-36,4,palette[j]);
            auto label=j==5?Str(L"其他"):t.rows[j].label();
            c.text({x+17,b.bottom()-52,width-26,32},c.fitLabel(label,width-26,13),13,muted);
            if(j!=5)hit({x,b.bottom()-52,width,32},{},t.rows[j].key());
        }
    } else {
        Box left{b.x,b.y,b.w*.68f,b.h},right{left.right()+gap,b.y,b.right()-left.right()-gap,b.h};
        c.rule(left.x,b.y,left.right(),b.y,line);c.card(right);
        c.text({b.x,b.y,173,56},v.range.days()==1?L"每小时在线时长":L"每日在线时长",16,ink,600);
        legend(left.right()-169,b.y+28,plotBlue,L"在线");
        legend(left.right()-86,b.y+28,teal,L"活跃");
        graph({b.x,b.y+61,left.w-8,b.h-118},history(v,2));
        c.text({b.x,b.bottom()-45,left.w-42,37},L"仅计算运行统计期间的清醒时长，暂停、锁屏与休眠不计入。",12.5f,muted);
        c.text({right.x+20,b.y,right.w-40,56},L"活跃与空闲",16,ink,600);
        float radius=std::clamp(b.h*.19f,43.f,88.f);
        float x=right.cx(),y=b.y+55+radius;
        c.ring(x,y,radius,track,13);
        double ratio=s[Active]/double(std::max<i64>(1,s.up()));
        auto arc=[&](double from,double to,Color col) {
            if(to<=from)return;
            vector<XY> line;
            int steps=std::max(2,int(220*(to-from)));
            for(int i=0;i<=steps;++i) {
                double t=(from+(to-from)*i/steps)*6.28318530718;
                line.push_back({x+radius*float(std::sin(t)),y-radius*float(std::cos(t))});
            }
            c.path(line,col,13);
        };
        if(s.up()){arc(ratio,1,orange);arc(0,ratio,teal);}
        c.text({x-radius,y-25,radius*2,33},decimal(ratio*100,0)+L"%",24,ink,650,Center);
        c.text({x-radius,y+6,radius*2,23},L"活跃",13,muted,400,Center);
        y+=radius+23;
        i64 longest=0,total=0;
        for(auto& boot:v.boots){longest=std::max(longest,boot.longest);total+=boot.longest;}
        vector<std::pair<Str,Str>> stats={{L"最长开机",duration(longest)},{L"平均开机",duration(total/std::max<i64>(1,v.boots.size()))},
            {L"未归档",duration(v.pending.up())}};
        float row=(b.bottom()-y-13)/3;
        for(auto& [name,value]:stats) {
            c.rule(right.x+20,y,right.right()-20,y);
            c.text({right.x+20,y,85,row},name,13,muted);
            c.text({right.x+100,y,right.w-120,row},value,14,ink,600,End);y+=row;
        }
    }
}
} // namespace lp
