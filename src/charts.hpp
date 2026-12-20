#pragma once
#include "draw.hpp"

namespace lp {
using XY=D2D1_POINT_2F;
enum class Units {Events,Bytes,Bits,BytesSec,BitsSec,Time};
inline Str measure(double value,Units unit,bool compact=false) {
    i64 v=i64(std::llround(value));
    switch(unit) {
    case Units::Bytes:case Units::Bits:return bytes(v,unit==Units::Bits);
    case Units::BytesSec:case Units::BitsSec:return bytes(v,unit==Units::BitsSec)+L"/s";
    case Units::Time:
        if(compact&&v>=3600000)return decimal(v/3600000.,v%3600000?1:0)+L" 小时";
        if(compact&&v>=60000)return decimal(v/60000.,v%60000?1:0)+L" 分钟";
        return duration(v);
    default:if(compact&&v>=1000000)return decimal(v/1e6,1)+L"M";
        if(compact&&v>=10000)return decimal(v/1e3,1)+L"k";
        return number(v);
    }
}
inline double ceilingOf(double top,Units u) {
    if(u==Units::Time) {
        for(double limit:{4000.,20000.,60000.,300000.,600000.,1800000.,3600000.,14400000.,43200000.,86400000.})
            if(top<=limit)return limit;
    }
    double v=std::max(1.,top/4);
    double scale=std::pow(10.,std::floor(std::log10(v)));
    for(double step:{1.,1.5,2.,2.5,3.,4.,5.,6.,8.,10.})
        if(step*scale>=v)return std::ceil(step*scale)*4;
    return v*4;
}
struct Series {
    Str a,b;
    Color first=blue,second=teal;
    Units units=Units::Events;
    vector<Point> points;
    bool live=false;
};
inline vector<std::pair<Str,Stats>> buckets(const View& v) {
    vector<std::pair<Str,Stats>> out;
    bool hourly=v.range.days()==1;
    const auto& index=hourly?v.hours:v.days;
    int from=hourly?0:v.range.a,to=hourly?23:v.range.b;
    int width=std::max(1,(to-from+400)/400);
    for(int t=from;t<=to;t+=width) {
        int end=std::min(to,t+width-1);
        Str label=hourly?two(t)+L":00":date(t,true);
        if(end!=t)label+=L" ~ "+date(end,true);
        Stats data;
        for(int k=t;k<=end;++k)if(auto i=index.find(k);i!=index.end())data+=i->second;
        out.emplace_back(label,data);
    }
    return out;
}
inline Series history(const View& v,int type,bool bits=false) {
    Series s;
    if(type==0){s.a=L"按键";s.b=L"点击";s.first=plotBlue;s.second=plotViolet;}
    if(type==1){s.a=L"下载";s.b=L"上传";s.first=plotBlue;s.second=teal;s.units=bits?Units::Bits:Units::Bytes;}
    if(type==2){s.a=L"在线";s.b=L"活跃";s.first=plotBlue;s.second=teal;s.units=Units::Time;}
    for(const auto& [label,n]:buckets(v)) {
        double a=type==0?n[Keys]:type==1?n[Download]:n.up();
        double b=type==0?n.clicks():type==1?n[Upload]:n[Active];
        s.points.push_back({label,a,b,!n.empty()});
    }
    return s;
}

// Uniform samples, with a shape-preserving cubic between them. If adjacent
// differences change sign, the slope is zero. No false peaks or negative rates.
inline vector<XY> smooth(const vector<XY>& p) {
    if(p.size()<3)return p;
    vector<float> slope(p.size());
    slope.front()=p[1].y-p[0].y;
    slope.back()=p.back().y-p[p.size()-2].y;
    for(size_t i=1;i+1<p.size();++i){
        float a=p[i].y-p[i-1].y,b=p[i+1].y-p[i].y;
        slope[i]=(a*b>0)?2*a*b/(a+b):0;
    }
    vector<XY> out{p.front()};
    for(size_t i=1;i<p.size();++i) {
        float dx=p[i].x-p[i-1].x;
        int steps=std::clamp(int(std::ceil(dx/1.8f)),3,32);
        for(int j=1;j<=steps;++j){
            float t=float(j)/steps,r=1-t;
            out.push_back({p[i-1].x+t*dx,(1+2*t)*r*r*p[i-1].y+t*r*r*slope[i-1]+
                (1+2*r)*t*t*p[i].y-t*t*r*slope[i]});
        }
    }
    return out;
}
inline void area(Canvas& c,vector<XY> points,float baseline,Color col,float opacity,float weight,bool curved) {
    if(points.empty())return;
    if(points.size()==1){c.dot(points[0].x,points[0].y,2,col);return;}
    if(curved)points=smooth(points);
    if(opacity>0&&!points.empty()) {
        const float start=points.front().x,end=points.back().x;
        auto poly=points;
        poly.push_back({end,baseline});poly.push_back({start,baseline});
        float top=std::min_element(points.begin(),points.end(),[](auto a,auto b){return a.y<b.y;})->y;
        auto fade=c.fade({0,top},{0,std::max(top+1,baseline)},col,col,opacity,.016f);
        c.path(poly,col,1,true,1,fade.Get());
    }
    c.path(points,col,weight);
}
struct Chart {
    Box plot{};
    int pin=-1,offset=0,span=0,total=0;
    double previous=0,goal=0;
    ULONGLONG change=0;
    Series held;
    bool frozen=false;
    float heldPhase=0;
    void reset(){*this={};}
    void release() {pin=-1;frozen=false;held={};}
    int index(float x)const{
        int n=span?span:total;
        if(plot.w<=0||n==0)return -1;
        return std::clamp(offset+int((x-plot.x)*n/plot.w),offset,offset+n-1);
    }
    void click(float x) {
        int i=index(x);
        if(i==pin)release();else pin=i;
    }
    void zoom(float x,int dir,bool pan) {
        if(total<5)return;
        int n=span?span:total;
        if(pan)offset=std::clamp(offset-dir*std::max(1,n/6),0,total-n);
        else {
            int next=std::clamp(int(std::round(n*(dir>0?.72:1.38))),4,total);
            offset=std::clamp(offset+int(std::round((x-plot.x)/plot.w*(n-next))),0,total-next);
            span=next==total?0:next;
        }
        release();
    }
    double scale(double target,bool animate) {
        auto now=GetTickCount64();
        if(!goal||!animate){goal=previous=target;return target;}
        double t=std::clamp((now-change)/400.,0.,1.);
        double current=previous+(goal-previous)*t*t*(3-2*t);
        if(target!=goal){previous=current;goal=target;change=now;}
        return current;
    }
    void draw(Canvas& c,Box box,const Series& input,float mx,float my,float phase,bool animate) {
        if(input.live&&pin>=0&&!frozen){held=input;heldPhase=phase;frozen=true;}
        const Series& data=frozen?held:input;
        if(frozen)phase=heldPhase;
        total=int(data.points.size());
        if(!total)return;
        if(span>total){span=offset=0;release();}
        int count=span?span:total;
        offset=std::clamp(offset,0,total-count);
        bool live=data.live;
        float axis=data.units==Units::Events?42.f:82.f;
        plot={box.x+1,box.y+10,box.w-axis-2,box.h-45};
        Box r=plot;
        double peak=0;bool any=false;
        for(int i=offset;i<offset+count;++i){
            auto& p=data.points[i];
            if(p.known){peak=std::max({peak,p.a,p.b});any=true;}
        }
        double limit=scale(ceilingOf(peak,data.units),animate&&live);
        float step=r.w/count;
        auto xx=[&](float i){return r.x+step*(i-offset+(live?1-phase:0));};
        auto yy=[&](double v){return r.bottom()-float(v/limit)*(r.h-2)-1;};

        for(int i=0;i<=4;++i){
            float y=r.bottom()-r.h*i/4;
            c.rule(r.x,y,r.right(),y,line,i==0?1.05f:.75f);
            c.text({r.right()+4,y-12,axis-4,24},measure(limit*i/4,data.units,true),12.5f,muted,400,End);
        }
        int major=std::min(count,std::max(2,int(r.w/98)));
        if(live||count==24) {
            for(int k=major;k>=3;--k)if(count%k==0){major=k;break;}
        }
        for(int k=0;k<=major;++k){
            int i=offset+int(std::round(double(k)*count/major));
            float x=r.x+(i-offset)*step;

            Str label;
            if(live)label=i==total?(frozen?L"固定时刻":L"现在"):L"−"+to_wstring(total-i)+L" 秒";
            else if(i<total)label=data.points[i].label.substr(0,5);
            else if(total==24&&data.points.front().label==L"00:00")label=L"24:00";
            else if(count>major)label=data.points[i-1].label.substr(0,5);
            if(!label.empty()){
                auto align=k==major?End:k==0?Start:Center;
                c.text({x-(align==End?74.f:align==Start?0.f:37.f),r.bottom()+9,74,21},label,12.5f,muted,400,align);
            }
        }
        c.rt->PushAxisAlignedClip(r.rect(),D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        if(!live&&any) {
            for(int i=offset;i<offset+count;) {
                if(data.points[i].known){++i;continue;}
                int j=i+1;
                while(j<offset+count&&!data.points[j].known)++j;
                Box gap{xx(float(i)),r.y,step*(j-i),r.h};
                c.rt->PushAxisAlignedClip(gap.rect(),D2D1_ANTIALIAS_MODE_ALIASED);
                c.fill(gap,mix(paper,rail,.54));
                for(float x=gap.x-gap.h;x<gap.right();x+=12)c.rule(x,gap.bottom(),x+gap.h,gap.y,line,.75f);
                if(gap.w>105)c.text(gap,L"无记录",12,subtle,400,Center);
                c.rt->PopAxisAlignedClip();i=j;
            }
        }
        for(int series=0;series<(data.b.empty()?1:2);++series){
            vector<XY> points;
            Color col=series?data.second:data.first;
            auto finish=[&]{
                area(c,points,r.bottom(),col,series?.105f:.31f,series?2.1f:2.55f,live);
                points.clear();
            };
            for(int i=std::max(0,offset-(live?1:0));i<offset+count;++i){
                const auto& p=data.points[i];
                if(!p.known){finish();continue;}
                float y=yy(series?p.b:p.a);
                points.push_back({xx(float(i)),y});
                if(!live)points.push_back({xx(float(i+1)),y});
            }
            if(live&&!points.empty())points.push_back({points.back().x+step,points.back().y});
            finish();
        }
        c.rt->PopAxisAlignedClip();
        if(live&&any&&data.points[offset+count-1].known){
            auto& p=data.points[offset+count-1];
            for(int k=0;k<2;++k){
                auto color=k?data.second:data.first;
                auto y=std::clamp(yy(k?p.b:p.a),r.y,r.bottom()-1);
                c.dot(r.right(),y,5.5f,paper);c.dot(r.right(),y,3.75f,color);
            }
        }
        if(!any)c.text(r,live?L"等待实时采样":L"这段时间没有记录",14,muted,400,Center);
        int i=pin>=0?pin:r.has(mx,my)?index(mx):-1;
        if(i>=offset&&i<offset+count&&any){
            auto& p=data.points[i];
            float x=xx(i+(live?0.f:.5f));
            c.rule(x,r.y,x,r.bottom(),mix(ink,paper,.48f),1.2f);
            if(p.known)for(int k=0;k<(data.b.empty()?1:2);++k){
                float y=std::clamp(yy(k?p.b:p.a),r.y,r.bottom());
                c.dot(x,y,5,paper);c.dot(x,y,3.4f,k?data.second:data.first);
            }
            Box tip{x+12,r.y+9,188,85};
            if(tip.right()>r.right())tip.x=x-tip.w-12;
            c.fill({tip.x-2,tip.y+2,tip.w+4,tip.h+2},0x000000,14,.09f);
            c.fill(tip,navy,13);c.border(tip,dark?0x646467:navy,13,1);
            c.text({tip.x+12,tip.y+5,164,22},p.label+(pin>=0?L"  ·  已固定":L""),12,0xc9d8ee,500);
            if(p.known)for(int k=0;k<(data.b.empty()?1:2);++k){
                float y=tip.y+30+k*23;
                c.dot(tip.x+15,y+11,3.5f,mix(k?data.second:data.first,paper,.28));
                c.text({tip.x+25,y,51,22},k?data.b:data.a,12.5f,white);
                c.text({tip.x+74,y,tip.w-86,22},measure(k?p.b:p.a,data.units),13,white,600,End);
            } else c.text({tip.x+12,tip.y+31,164,32},L"无记录",13,white);
        }
    }
};
inline void spark(Canvas& c,Box r,const vector<double>& data,Color col,float phase,bool curved=true) {
    if(data.size()<2)return;
    double top=*std::max_element(data.begin(),data.end());
    if(top<=0)return;
    vector<XY> p;
    float step=r.w/(data.size()-1);
    for(size_t i=0;i<data.size();++i){
        XY pt{r.x+(float(i)-phase)*step,r.bottom()-float(data[i]/top)*(r.h-2)-1};
        if(!curved&&!p.empty())p.push_back({pt.x,p.back().y});
        p.push_back(pt);
    }
    if(curved)p.push_back({p.back().x+step,p.back().y});
    c.rt->PushAxisAlignedClip(r.rect(),D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    area(c,p,r.bottom(),col,.23f,1.55f,curved);
    c.rt->PopAxisAlignedClip();
}
} // namespace lp
