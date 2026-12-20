#pragma once
#include "commands.hpp"
#include "date_panel.hpp"

namespace lp {
struct Dropdown {
    static constexpr int pending=-2,cancel=-1,clearQuery=-10,scrollBar=-11;
    Command kind=NoOp;
    vector<Str> items,labels;
    vector<int> rows;
    Str query;
    Box trigger{},box{};
    int selected=-1,hot=-1,first=0,capacity=0,result=pending,now=0;
    float width=0,height=0;
    bool calendar=false,drag=false,paused=false;
    float dragOffset=0;
    DatePanel dates;
    bool open()const{return kind!=NoOp;}
    void close(){*this=Dropdown{};}
    bool searchable()const{return kind==SelectApp;}
    const Str& label(int id)const{return labels.empty()?items[id]:labels[id];}
    void setLabels(vector<Str> names){
        if(names.size()!=items.size()||labels==names)return;
        labels=std::move(names);
        if(query.empty())return;
        int old=hot>=0?rows.at(hot):-1;
        filter();
        auto pos=std::find(rows.begin(),rows.end(),old);
        if(pos!=rows.end()){hot=int(pos-rows.begin());reveal(hot);}
    }
    float rowHeight()const{return kind==ExportFile?48.f:searchable()?38.f:36.f;}
    bool split(int id)const{
        return (kind==Period&&id==7)||(kind==SnapshotInterval&&id==3)||
               (kind==ClearData&&id==3)||(kind==TrayMenu&&id==3);
    }
    int maxScroll()const{return std::max(0,int(rows.size())-capacity);}
    void reveal(int idx){
        if(idx<first)first=idx;
        if(idx>=first+capacity)first=idx-capacity+1;
        first=std::clamp(first,0,maxScroll());
    }
    void filter(){
        rows.clear();
        auto term=lower(query);
        for(int i=0;i<int(items.size());++i)
            if(term.empty()||lower(items[i]).find(term)!=Str::npos||
               (!labels.empty()&&lower(labels[i]).find(term)!=Str::npos))rows.push_back(i);
        first=0;hot=rows.empty()?-1:0;
    }
    void layout(){
        float w=kind==Period?242:kind==SnapshotInterval?180:kind==ExportFile?237:
                kind==SelectApp?300:kind==ClearData?248:216;
        float row=rowHeight();
        float below=height-trigger.bottom()-19,above=trigger.y-19;
        capacity=int(items.size());
        if(searchable()){
            int fit=int((std::max(below,above)-62)/row);
            capacity=std::min(capacity,std::clamp(fit,3,9));
        }
        float h=16+row*capacity+(searchable()?46:0);
        for(int id=0;id<capacity;++id)if(split(id))h+=9;
        if(calendar){w=DatePanel::width;h=DatePanel::height;}
        else w=std::max(w,trigger.w);
        if(kind==TrayMenu){box={0,0,w,h};return;}
        float x=trigger.right()-w;
        float y=below>=h||below>=above?trigger.bottom()+7:trigger.y-7-h;
        box={std::clamp(x,12.f,std::max(12.f,width-w-12)),std::clamp(y,12.f,std::max(12.f,height-h-12)),w,h};
    }
    void begin(Command command,vector<Str> choices,int value,Box anchor,float w,float h,Range saved={}){
        close();
        kind=command;trigger=anchor;width=w;height=h;items=std::move(choices);
        selected=value>=0&&value<int(items.size())?value:-1;
        now=today();dates.begin(saved,now);
        filter();layout();reveal(std::max(0,selected));hot=-1;
    }
    void changeCalendar(bool active){
        calendar=active;layout();hot=-1;
    }
    Box rowBox(int i)const{
        int idx=rows[i];
        float y=box.y+8+(searchable()?46.f:0.f)+(i-first)*rowHeight();
        if(split(idx))y+=9;
        return {box.x+7,y,box.w-14-(maxScroll()?8:0),rowHeight()};
    }
    Box trackBox()const{return {box.right()-11,box.y+56,9,capacity*rowHeight()-4};}
    Box thumbBox()const{
        auto t=trackBox();
        float thumb=std::max(23.f,t.h*capacity/std::max(1,int(rows.size())));
        return {t.x+2,t.y+(t.h-thumb)*first/std::max(1,maxScroll()),4,thumb};
    }
    Box clearBox()const{return {box.right()-45,box.y+13,30,30};}
    int at(float x,float y)const{
        if(!box.has(x,y))return -1;
        if(calendar)return dates.at(box,x,y);
        if(searchable()&&!query.empty()&&clearBox().has(x,y))return clearQuery;
        if(maxScroll()&&trackBox().has(x,y))return scrollBar;
        for(int i=first;i<std::min(int(rows.size()),first+capacity);++i)
            if(rowBox(i).has(x,y))return i;
        return -1;
    }
    void point(float x,float y){
        if(drag){
            auto track=trackBox(),thumb=thumbBox();
            first=std::clamp(int(std::round((y-dragOffset-track.y)*maxScroll()/(track.h-thumb.h))),0,maxScroll());
            return;
        }
        if(calendar){dates.hot=at(x,y);dates.keyboard=false;}
        else hot=at(x,y);
    }
    void press(float x,float y){
        if(!calendar&&at(x,y)==scrollBar){
            auto thumb=thumbBox();
            if(y>=thumb.y&&y<=thumb.bottom()){drag=true;dragOffset=y-thumb.y;}
            else first=std::clamp(first+(y<thumb.y?-capacity:capacity),0,maxScroll());
        }
    }
    void choose(int index){
        if(index<0||index>=int(rows.size()))return;
        int value=rows[index];
        if(kind==Period&&value==7)changeCalendar(true);
        else result=value;
    }
    void release(float x,float y){
        if(drag){drag=false;return;}
        if(!box.has(x,y)){result=cancel;return;}
        int id=at(x,y);
        if(calendar){
            dates.keyboard=false;
            if(id==DatePanel::Back)changeCalendar(false);
            else if(id==DatePanel::Cancel)result=cancel;
            else if(id==DatePanel::Apply)result=7;
            else dates.activate(id);
        }else if(id==clearQuery){query.clear();filter();}
        else choose(id);
    }
    void scroll(int steps){
        if(calendar){dates.turn(steps);return;}
        if(!maxScroll())return;
        first=std::clamp(first+steps*3,0,maxScroll());
        hot=-1;
    }
    void character(wchar_t ch){
        if(!searchable())return;
        if(ch==L'\b'){
            if(query.empty())return;
            wchar_t last=query.back();query.pop_back();
            if(last>=0xdc00&&last<=0xdfff&&!query.empty()&&query.back()>=0xd800&&query.back()<=0xdbff)query.pop_back();
        }else if(ch>=32&&ch!=127&&query.size()<80&&!(ch==32&&query.empty()))query.push_back(ch);
        else return;
        filter();
    }
    void calendarKey(unsigned code,bool shift,bool ctrl){
        auto& d=dates;
        d.keyboard=true;
        if(code==VK_TAB){
            int step=d.hot==DatePanel::Apply?1:d.hot==DatePanel::Cancel?2:0;
            int choices[]={DatePanel::Empty,DatePanel::Apply,DatePanel::Cancel};
            d.hot=choices[(step+(shift?2:1))%3];return;
        }
        if(code==VK_RETURN||code==VK_SPACE){
            if(d.hot==DatePanel::Cancel){result=cancel;return;}
            if(d.hot==DatePanel::Apply){result=7;return;}
            if(d.months){d.months=false;d.hot=DatePanel::Empty;return;}
            bool complete=d.anchor>=0;
            d.select(d.cursor);d.hot=complete?DatePanel::Apply:DatePanel::Empty;return;
        }
        if(code==VK_PRIOR||code==VK_NEXT){
            d.moveTo(d.shift((code==VK_PRIOR?-1:1)*(ctrl||d.months?12:1)));return;
        }
        if(code==VK_HOME||code==VK_END){d.moveTo(code==VK_HOME?d.month:d.limit);return;}
        int delta=code==VK_LEFT?-1:code==VK_RIGHT?1:code==VK_UP?-7:code==VK_DOWN?7:0;
        if(!delta)return;
        if(d.months)d.moveTo(d.shift(std::abs(delta)==7?delta/7*3:delta));
        else d.moveTo(d.cursor+delta);
    }
    void key(unsigned code,bool shift=false,bool ctrl=false){
        if(code==VK_ESCAPE){result=cancel;return;}
        if(calendar){calendarKey(code,shift,ctrl);return;}
        if(code==VK_TAB){result=cancel;return;}
        int n=int(rows.size());
        if(!n)return;
        int idx=hot>=0?hot:query.empty()?selected:-1;
        if(code==VK_RETURN||(code==VK_SPACE&&!searchable())){
            choose(idx>=0?idx:0);return;
        }
        switch(code){
        case VK_UP:idx=idx<=0?n-1:idx-1;break;
        case VK_DOWN:idx=(idx+1)%n;break;
        case VK_HOME:idx=0;break;
        case VK_END:idx=n-1;break;
        case VK_PRIOR:idx=std::max(0,idx-capacity);break;
        case VK_NEXT:idx=std::min(n-1,idx+capacity);break;
        default:return;
        }
        hot=idx;reveal(idx);
    }
    Str hint(int id)const{
        if(kind==ExportFile)return id?L"PNG":L"CSV";
        if(kind!=Period||id>5)return {};
        auto r=rangeOf(id,now,0,{});
        if(id==5)return to_wstring(int(dateOf(now).year()))+L" 年";
        if(id==4)return two(systemDay(r.a).wMonth)+L" 月 – "+two(systemDay(r.b).wMonth)+L" 月";
        if(id==3)return to_wstring(systemDay(now).wMonth)+L" 月";
        auto shortDate=[](int day){auto t=systemDay(day);return two(t.wMonth)+L"/"+two(t.wDay);};
        return id<2?shortDate(r.a):shortDate(r.a)+L" – "+shortDate(r.b);
    }
    Icon symbol(int id)const{
        if(kind==ExportFile)return id?Photo:GridFile;
        if(kind==ClearData){constexpr Icon icons[]={Kbd,Net,Clock,Trash};return icons[id];}
        if(kind==TrayMenu){const Icon icons[]={Home,paused?Play:Pause,Save,Power};return icons[id];}
        if(kind==SelectApp)return AppsIcon;
        return None;
    }
    void draw(Canvas& c,bool floating=true,const std::function<void(float,float,int)>& appIcon={})const{
        Color sheet=dark?0x2c2c2e:white;
        if(floating&&!increasedContrast){
            for(int i=14;i>=1;--i){
                auto shadow=box.pad(-float(i));shadow.y+=4;
                c.fill(shadow,0x061129,15+i,(dark?.054f:.021f)*(15-i)/14);
            }
            c.fill({box.x,box.y+1,box.w,box.h+2},0x000000,15,dark?.18f:.04f);
        }
        c.fill(box,sheet,15);
        c.border(box,increasedContrast?ink:dark?0x515155:0xdedfe5,15,increasedContrast?1.5f:.85f);
        if(calendar){dates.draw(c,box);return;}
        if(searchable()){
            Box field{box.x+11,box.y+11,box.w-22,34};
            c.fill(field,dark?0x3a3a3e:0xf1f1f4,10);
            c.icon(Search,field.x+10,field.cy()-8,16,muted);
            auto text=query;
            while(text.size()>1&&c.width(text,13.5f)>field.w-72)text.erase(0,1);
            c.text({field.x+34,field.y,field.w-68,field.h},text.empty()?L"搜索应用名或进程名":text,13.5f,text.empty()?muted:ink);
            float caret=field.x+33+(text.empty()?0:c.width(text,13.5f)+2);
            c.rule(caret,field.cy()-8,caret,field.cy()+8,blue,1.35f);
            if(!query.empty()){
                auto b=clearBox();c.dot(b.cx(),b.cy(),7,hot==clearQuery?blue:muted);
                for(float dir:{-1.f,1.f})c.rule(b.cx()-2.4f,b.cy()-dir*2.4f,b.cx()+2.4f,b.cy()+dir*2.4f,sheet,1.4f);
            }
            if(rows.empty())c.text({box.x,box.y+48,box.w,box.h-54},L"没有匹配的应用",14,muted,400,Center);
        }
        for(int i=first;i<std::min(first+capacity,int(rows.size()));++i){
            int id=rows[i];
            bool active=selected==id,hover=hot==i;
            bool danger=kind==ClearData&&id==3;
            auto r=rowBox(i);
            if(split(id))c.rule(r.x+10,r.y-4.5f,r.right()-10,r.y-4.5f,line);
            if(hover||active)c.fill({r.x,r.y+1,r.w,r.h-2},hover?(danger?0xb52a2a:primary):selection,9);
            Color fg=hover?white:danger?red:active?blue:ink;
            float x=r.x+13,y=r.cy();
            bool hasCheck=kind==Period||kind==SnapshotInterval;
            if(hasCheck){
                if(active)c.icon(Check,x-3,y-8,16,fg);
                x+=22;
            }
            auto icon=symbol(id);
            if(icon!=None){
                Color col=hover?white:danger?red:kind==ExportFile?(id?blue:teal):active?blue:muted;
                if(kind==SelectApp&&id>0&&appIcon)appIcon(x-2,y-10,id);
                else c.icon(icon,x-1,y-9,18,col);
                x+=28;
            }
            float end=r.right()-13;
            if(kind==SelectApp&&active){c.icon(Check,end-15,y-8,16,fg);end-=25;}
            if(kind==Period&&id==7){c.icon(Next,end-13,y-7,14,hover?white:muted);end-=19;}
            auto sub=hint(id);
            if(!sub.empty()){
                c.text({end-105,r.y,105,r.h},sub,12.5f,hover?white:active?blue:muted,500,End);
                end-=kind==ExportFile?46:98;
            }
            auto text=searchable()?c.fitLabel(label(id),end-x,14,active?600:450):label(id);
            c.text({x,r.y,end-x,r.h},text,14,fg,active?600:450);
        }
        if(maxScroll())c.fill(thumbBox(),muted,2,drag?.85f:.56f);
    }
};
} // namespace lp
