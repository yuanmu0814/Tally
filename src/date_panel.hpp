#pragma once
#include "draw.hpp"
namespace lp {

// The range stays private to the dropdown until the user applies it.
struct DatePanel {
    static constexpr float width=336,height=397;
    enum Control {Empty=-1,Back=-2,Previous=-3,NextPage=-4,Title=-5,Today=-6,Cancel=-7,Apply=-8,Month=-20};
    int limit=today(),month=monthStart(limit),cursor=limit,anchor=-1,hot=Empty;
    bool months=false,keyboard=false;
    Range draft{limit-6,limit};

    void begin(Range saved,int now){
        limit=now;
        draft.b=std::clamp(saved.b,0,now);
        draft.a=std::clamp(saved.a,0,draft.b);
        cursor=draft.b;month=monthStart(cursor);
        anchor=hot=-1;months=keyboard=false;
    }
    void select(int d){
        if(d<0||d>limit)return;
        cursor=d;month=monthStart(d);
        if(anchor<0){draft={d,d};anchor=d;}
        else{draft={std::min(anchor,d),std::max(anchor,d)};anchor=-1;}
    }
    Range preview()const{
        int d=keyboard?cursor:hot;
        if(anchor>=0&&d>=0&&d<=limit)return {std::min(anchor,d),std::max(anchor,d)};
        return draft;
    }
    int shift(int delta)const{
        int dest=monthStart(month,delta);
        return std::clamp(std::min(dest+cursor-month,monthStart(dest,1)-1),0,limit);
    }
    void moveTo(int d){
        cursor=std::clamp(d,0,limit);month=monthStart(cursor);hot=Empty;
    }
    bool allowed(int delta)const{
        if(months){
            int y=int(dateOf(month).year())+(delta<0?-1:1);
            return y>=1970&&y<=int(dateOf(limit).year());
        }
        auto target=monthStart(month,delta);
        return target>=0&&target<=monthStart(limit);
    }
    void turn(int step){
        if(allowed(step))moveTo(shift(step*(months?12:1)));
    }
    template <class Fn> void layout(Box b,Fn item)const{
        item(Back,Box{b.x+10,b.y+10,32,32});
        item(Title,Box{b.x+46,b.y+10,154,32});
        item(Previous,Box{b.right()-82,b.y+10,32,32});
        item(NextPage,Box{b.right()-44,b.y+10,32,32});
        if(months){
            for(int i=0;i<12;++i)item(Month-i,Box{b.x+15+(i%3)*102,b.y+56+(i/3)*59,102,59});
        } else {
            int first=weekday(month);
            for(int d=month;d<monthStart(month,1);++d){
                int i=first+d-month;
                item(d,Box{b.x+14+i%7*44,b.y+80+i/7*36,44,36});
            }
        }
        item(Today,Box{b.x+11,b.bottom()-47,62,34});
        item(Cancel,Box{b.right()-171,b.bottom()-47,72,34});
        item(Apply,Box{b.right()-90,b.bottom()-47,77,34});
    }
    int monthAt(int id)const{return monthStart(month,Month-id-int(unsigned(dateOf(month).month()))+1);}
    bool enabled(int id)const{
        if(id==Previous)return allowed(-1);
        if(id==NextPage)return allowed(1);
        if(id<=Month)return monthAt(id)<=limit;
        return id!=Empty&&id<=limit;
    }
    int at(Box b,float x,float y)const{
        int id=Empty;
        layout(b,[&](int value,Box r){if(r.has(x,y)&&enabled(value))id=value;});
        return id;
    }
    void activate(int id){
        if(!enabled(id))return;
        if(id>=0)select(id);
        else if(id==Title){months=!months;hot=Empty;}
        else if(id==Previous||id==NextPage)turn(id==Previous?-1:1);
        else if(id==Today){moveTo(limit);months=false;}
        else if(id<=Month){moveTo(monthAt(id));months=false;}
    }
    void draw(Canvas& c,Box b)const{
        Range span=preview();
        auto current=systemDay(month);
        if(!months)for(int i=0;i<7;++i)c.text({b.x+14+i*44,b.y+47,44,29},Str(1,L"一二三四五六日"[i]),12.5f,muted,500,Center);
        c.rule(b.x+16,b.y+302,b.right()-16,b.y+302,line);
        auto compact=[](int d){Str s=date(d);std::replace(s.begin(),s.end(),L'-',L'.');return s;};
        c.text({b.x+18,b.y+305,221,34},compact(span.a)+L"  –  "+compact(span.b),13,ink,500);
        c.text({b.right()-107,b.y+305,89,34},number(span.days())+L" 天",13,blue,550,End);
        layout(b,[&](int id,Box r){
            bool hover=hot==id,ok=enabled(id);
            Color fg=ok?ink:mix(paper,muted,.46);
            if(id>=0){
                bool end=id==span.a||id==span.b;
                if(span.has(id)){
                    float left=id==span.a?r.cx():r.x,right=id==span.b?r.cx():r.right();
                    c.fill({left,r.y+3,right-left,30},selection);
                }
                if(end)c.dot(r.cx(),r.cy(),15,primary);
                else if(hover)c.dot(r.cx(),r.cy(),15,selection);
                if(keyboard&&id==cursor&&hot==Empty)c.ring(r.cx(),r.cy(),16.7f,blue,1.3f);
                if(id==limit&&!end)c.dot(r.cx(),r.cy()+11,1.9f,blue);
                c.text(r,to_wstring(id-month+1),14,end?white:id==limit?blue:fg,end||id==limit?600:450,Center);
            } else if(id<=Month) {
                bool active=monthAt(id)==month;
                if(active||hover)c.fill(r.pad(5),active?primary:selection,11);
                c.text(r,to_wstring(Month-id+1)+L" 月",15,active?white:fg,500,Center);
            } else if(id==Title){
                Str t=to_wstring(current.wYear)+L" 年";
                if(!months)t+=L" "+to_wstring(current.wMonth)+L" 月";
                c.text({r.x+4,r.y,r.w-26,r.h},t,16,hover?blue:ink,600);
                c.icon(months?ChevronUp:Chev,r.x+9+c.width(t,16,600),r.cy()-7,14,blue);
            } else if(id==Apply||id==Cancel||id==Today){
                if(id!=Today||hover)c.fill(r,id==Apply?(hover?0x005bbf:primary):hover?selection:track,17);
                c.text(r,id==Apply?L"应用":id==Cancel?L"取消":L"今天",14,id==Apply?white:id==Today?blue:ink,550,Center);
                if(keyboard&&hover)c.border(r.pad(-2),blue,19,1.4f);
            } else {
                if(hover)c.fill(r,track,16);
                c.icon(id==NextPage?Next:Prev,r.cx()-9,r.cy()-9,18,id==Back?blue:fg);
            }
        });
    }
};
} // namespace lp
