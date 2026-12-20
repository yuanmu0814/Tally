#pragma once
#include "ui.hpp"
namespace lp {
struct KeyBox {int vk;float x,y,width=1,height=1;Str label{};};
inline vector<KeyBox> keyboardLayout(bool compact){
    vector<KeyBox> keys;
    auto add=[&](int code,float x,float y,float width=1,Str label={},float height=1){
        keys.push_back({code,x,y,width,height,label.empty()?keyName(code):label});
    };
    add(VK_ESCAPE,0,0);
    for(int i=0;i<12;++i)add(VK_F1+i,1.95f+i+i/4*.525f,0);
    float y=1.22f;
    auto row=[&](float x,float at,std::initializer_list<int> codes){
        for(int code:codes)add(code,x++,at);
    };
    row(0,y,{VK_OEM_3,'1','2','3','4','5','6','7','8','9','0',VK_OEM_MINUS,VK_OEM_PLUS});
    add(VK_BACK,13,y,2,L"Back");
    add(VK_TAB,0,++y,1.5f);
    row(1.5f,y,{'Q','W','E','R','T','Y','U','I','O','P',VK_OEM_4,VK_OEM_6});
    add(VK_OEM_5,13.5f,y,1.5f);
    add(VK_CAPITAL,0,++y,1.75f,L"Caps");
    row(1.75f,y,{'A','S','D','F','G','H','J','K','L',VK_OEM_1,VK_OEM_7});
    add(VK_RETURN,12.75f,y,2.25f);
    add(VK_LSHIFT,0,++y,2.25f,L"Shift");
    row(2.25f,y,{'Z','X','C','V','B','N','M',VK_OEM_COMMA,VK_OEM_PERIOD,VK_OEM_2});
    add(VK_RSHIFT,12.25f,y,2.75f,L"Shift");
    add(VK_LCONTROL,0,++y,1.25f,L"Ctrl");add(VK_LWIN,1.25f,y,1.25f,L"Win");add(VK_LMENU,2.5f,y,1.25f,L"Alt");
    add(VK_SPACE,3.75f,y,6.25f);
    add(VK_RMENU,10,y,1.25f,L"Alt");add(VK_RWIN,11.25f,y,1.25f,L"Win");add(VK_APPS,12.5f,y,1.25f);
    add(VK_RCONTROL,13.75f,y,1.25f,L"Ctrl");
    float x=15.4f;
    add(VK_SNAPSHOT,x,0,1,L"Prt");add(VK_SCROLL,x+1,0,1,L"Scr");add(VK_PAUSE,x+2,0,1,L"Pau");
    add(VK_INSERT,x,1.22f,1,L"Ins");add(VK_HOME,x+1,1.22f,1,L"Hm");add(VK_PRIOR,x+2,1.22f,1,L"PgU");
    add(VK_DELETE,x,2.22f,1,L"Del");add(VK_END,x+1,2.22f);add(VK_NEXT,x+2,2.22f,1,L"PgD");
    add(VK_UP,x+1,4.22f);row(x,5.22f,{VK_LEFT,VK_DOWN,VK_RIGHT});
    if(!compact){
        x=18.8f;
        add(VK_NUMLOCK,x,1.22f,1,L"Num");add(VK_DIVIDE,x+1,1.22f,1,L"/");add(VK_MULTIPLY,x+2,1.22f,1,L"*");add(VK_SUBTRACT,x+3,1.22f,1,L"−");
        for(int i=1;i<10;++i)add(VK_NUMPAD0+i,x+(i-1)%3,4.22f-(i-1)/3,1,to_wstring(i));
        add(VK_ADD,x+3,2.22f,1,L"+",2);add(numEnter,x+3,4.22f,1,L"↵",2);
        add(VK_NUMPAD0,x,5.22f,2,L"0");add(VK_DECIMAL,x+2,5.22f,1,L".");
    }
    return keys;
}
inline void Screen::keyboard(Box b){
    c.rule(b.x,b.y,b.right(),b.y,line);
    c.text({b.x,b.y,164,58},u.compact?L"QWERTY  ·  87 键":L"QWERTY  ·  104 键",15,ink,600);
    button({b.x+165,b.y+13,104,32},u.compact?L"显示数字区":L"隐藏数字区",{Layout});
    filterBox({b.right()-374,b.y+13,207,32});
    segment({b.right()-155,b.y+13,155,32},{L"热力图",L"次数"},u.keyValues,KeyValues);
    i64 peak=0,total=0;Str favorite;
    for(auto& [k,n]:v.keys){total+=n;if(n>peak){peak=n;favorite=keyName(k);}}
    float units=u.compact?18.4f:22.8f;
    float width=std::min((b.w-24)/units,(b.h-142)/5.35f);
    float height=std::min((b.h-138)/6.22f,width*1.09f);
    float x=b.cx()-width*units/2,y=b.cy()-height*6.22f/2+4;
    Box frame{x-12,y-12,width*units+24,height*6.22f+25};
    c.fill({frame.x-1,frame.y+4,frame.w+2,frame.h},0,19,.055f);
    c.fill({frame.x,frame.y+2,frame.w,frame.h},dark?0x151518:0xc8c9ce,19);
    c.blend(frame,dark?0x48494d:0xf2f3f5,dark?0x303136:0xe3e5e9,19,true);
    c.border(frame,dark?0x56565c:0xd8dadd,19,.9f);
    for(auto& key:keyboardLayout(u.compact)){
        Box r{x+width*key.x,y+height*key.y,width*key.width,height*key.height};
        r=r.pad(2.3f);
        i64 n=v.keys.count(key.vk)?v.keys.at(key.vk):0;
        double t=n?std::log1p(double(n))/std::log1p(double(peak)):0;
        bool hover=hit(r,{},keyName(key.vk)+L"     "+number(n)+L" 次   ·   "+decimal(100.*n/std::max<i64>(1,total))+L"%");
        Color keycap=dark?0x24252au:0xfdfdfdu;
        auto col=u.keyValues?mix(keycap,selection,t):n?heatColor(t):keycap;
        Color label=bestInk(col);
        c.fill({r.x,r.y+1.55f,r.w,r.h},mix(col,0,.18f),7);
        c.fill(r,col,7);
        if(hover)c.border(r.pad(-1),blue,8,2);
        float font=std::clamp(std::min(r.w/3.05f,r.h*.44f),10.5f,15.f);
        if(u.keyValues){
            c.text({r.x,r.y,r.w,r.h*.47f},key.label,r.h<30?9.5f:11.f,label,500,Center);
            c.text({r.x,r.y+r.h*.39f,r.w,r.h*.6f},n>=10000?decimal(n/1000.,1)+L"k":to_wstring(n),r.h<30?11.f:12.f,label,600,Center);
        } else c.text(r,u.keyValues?number(n):key.label,font,label,500,Center);
    }
    float fy=std::min(b.bottom()-35,frame.bottom()+27);
    Str note=!a.options.keyMap?L"键位统计已关闭，可在设置中开启":
        peak?L"热图记录  "+number(total)+L" 次    ·    最常用  "+favorite+L"  "+number(peak)+L" 次":L"移动鼠标到键位上，查看使用次数和占比";
    c.text({b.x,fy,b.w-232,31},note,13,muted);
    if(!u.keyValues)scale(b.right()-166,fy+5);
}
inline void Screen::mouse(Box b) {
    float cw=std::clamp(b.w*.28f,274.f,370.f);
    Box mapBox{b.x,b.y,b.w-cw-gap,b.h},right{b.right()-cw,b.y,cw,b.h};
    c.card(mapBox);c.card(right);
    c.text({b.x+20,b.y,210,55},L"屏幕点击分布",16,ink,600);
    filterBox({mapBox.right()-225,b.y+12,205,32});
    float height=std::min(b.h-107,(mapBox.w-65)*9/16);
    Box grid{mapBox.cx()-height*8/9,b.y+55+(b.h-107-height)/2,height*16/9,height};
    c.fill(grid.pad(-7),0x1f2128,10);
    u.mouseHeat.draw(c,grid,v,u.exporting);
    if(v.heat.empty()){
        Box label{grid.cx()-84,grid.cy()-18,168,36};
        c.fill(label,0x22234f,18,.80f);
        c.text(label,a.options.mouseMap?L"暂无点击记录":L"已关闭点击热力图",14,white,500,Center);
    } else if(grid.has(mx,my)){
        tip=MouseHeat::readout(v,grid,mx,my);
        c.ring(mx,my,8,0x22234f,3.f);
        c.ring(mx,my,8,white,1.6f);
    }
    float bar=std::clamp(mapBox.w-342,68.f,126.f);
    c.text({b.x+20,b.bottom()-42,mapBox.w-bar-100,38},L"虚拟桌面   ·   "+gridSize()+L" 分区",12.5f,muted);
    MouseHeat::legend(c,{mapBox.right()-46-bar,b.bottom()-27,bar,8});
    c.text({right.x+20,b.y,cw-40,55},L"鼠标按键",16,ink,600);
    Stats m=v.sum;
    if(!u.appFilter.empty())m=v.apps.count(u.appFilter)?v.apps.at(u.appFilter):Stats{};
    float x=right.cx(),y=right.y+50,sz=std::clamp(b.h*.305f,78.f,133.f),mw=sz*.68f;
    c.fill({x-mw/2,y,mw,sz},track,mw/2);
    c.rt->PushAxisAlignedClip(Box{x-mw/2,y,mw/2,sz*.47f}.rect(),D2D1_ANTIALIAS_MODE_ALIASED);
    c.fill({x-mw/2,y,mw,sz},plotBlue,mw/2);c.rt->PopAxisAlignedClip();
    c.rt->PushAxisAlignedClip(Box{x,y,mw/2,sz*.47f}.rect(),D2D1_ANTIALIAS_MODE_ALIASED);
    c.fill({x-mw/2,y,mw,sz},plotViolet,mw/2);c.rt->PopAxisAlignedClip();
    c.rule(x,y,x,y+sz*.47f,white,2);
    c.fill({x-5,y+sz*.115f,10,sz*.25f},teal,5);c.border({x-5,y+sz*.115f,10,sz*.25f},white,5,1.5f);
    c.icon(Mouse,x-11,y+sz*.66f,22,0x9aaec9);
    y+=sz+11;
    float row=(b.bottom()-y-14)/5;
    Str names[]={L"左键",L"右键",L"中键",L"侧键 1",L"侧键 2"};
    for(int i=0;i<5;++i) {
        i64 n=m[Left+i];
        c.dot(right.x+24,y+row/2,4,palette[i]);
        c.text({right.x+36,y,80,row},names[i],13,muted);
        c.text({right.x+90,y,cw-183,row},number(n),14,ink,600,End);
        c.text({right.right()-83,y,63,row},decimal(100.*n/std::max<i64>(m.clicks(),1))+L"%",13,muted,400,End);
        y+=row;
    }
}
inline void Screen::input(Box b) {
    float height=std::clamp(b.h*.193f,95.f,112.f);
    auto s=v.sum;
    if((u.sub==0||u.sub==1||u.sub==4)&&!u.appFilter.empty())s=v.apps.count(u.appFilter)?v.apps.at(u.appFilter):Stats{};
    auto& n=v.now;
    if(u.sub==1)
        metrics({b.x,b.y,b.w,height},{
            {L"点击次数",number(s.clicks()),L"昨天  "+number(v.yesterday.clicks())+L" 次",Mouse,teal},
            {L"滚轮滚动",number(s[Wheel])+L" 格",L"含横向与纵向滚动",Refresh,blue},
            {L"移动距离",distance(s[Millimeters]),number(s[Pixels])+L" 像素  ·  估算值",Monitor,violet},
            {L"累计点击",number(v.all.clicks()),L"未归档  "+number(v.pending.clicks())+L" 次",Archive,orange}});
    else if(u.sub==4)
        metrics({b.x,b.y,b.w,height},{
            {L"组合键",number(s[Combos]),L"所选时段",Bolt,blue},
            {L"不同组合",number(v.combos.size()),L"含 Ctrl、Alt 或 Win",Kbd,teal},
            {L"今天",number(n[Combos]),L"全部应用",Clock,violet},
            {L"累计组合键",number(v.all[Combos]),L"未归档  "+number(v.pending[Combos])+L" 次",Archive,orange}});
    else metrics({b.x,b.y,b.w,height},{
        {L"按键次数",number(s[Keys]),L"组合键  "+number(s[Combos])+L" 次",Kbd,blue},
        {L"今天",number(n[Keys]),L"点击  "+number(n.clicks())+L" 次",Calendar,teal},
        {L"昨天",number(v.yesterday[Keys]),L"点击  "+number(v.yesterday.clicks())+L" 次",Clock,violet},
        {L"累计按键",number(v.all[Keys]),L"未归档  "+number(v.pending[Keys])+L" 次",Archive,orange}});
    b.y+=height+gap;b.h-=height+gap;
    if(u.sub==0)keyboard(b);
    if(u.sub==1)mouse(b);
    if(u.sub==2)table(b,L"按应用统计",L"点击应用行查看键盘热力图，鼠标和组合键页也会应用该筛选。");
    if(u.sub==3)table(b,v.range.days()==1?L"小时记录":L"每日记录",L"只显示有统计记录的时段。点击列名排序，滚轮翻页。",false);
    if(u.sub==4)table(b,L"组合键频率",L"只统计含 Ctrl、Alt 或 Win 的快捷键，按住不放只计一次。",false);
}
} // namespace lp
