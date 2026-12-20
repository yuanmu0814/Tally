#pragma once
#include "charts.hpp"
#include "network.hpp"

namespace lp {
// Spherical Equal Earth projection. Map-space width is 1000, centered at (0,0).
inline XY projectEarth(double lng,double lat){
    constexpr double rad=3.14159265358979323846/180.,m=.86602540378443865;
    constexpr double a=1.340264,b=-.081106,c=.000893,d=.003796;
    constexpr double scale=500*m*a/(180*rad);
    double t=std::asin(m*std::sin(lat*rad)),t2=t*t,t6=t2*t2*t2;
    double x=lng*rad*std::cos(t)/(m*(a+3*b*t2+t6*(7*c+9*d*t2)));
    double y=t*(a+b*t2+t6*(c+d*t2));
    return {float(x*scale),float(-y*scale)};
}
struct Land {
    Str zh,en;
    XY label{};
    vector<vector<XY>> rings;
    Box bounds{};
    bool contains(XY p)const{
        if(!bounds.has(p.x,p.y))return false;
        bool inside=false;
        for(const auto& ring:rings) {
            XY prev=ring.back();
            for(XY cur:ring) {
                if((cur.y>p.y)!=(prev.y>p.y)&&
                   p.x<(prev.x-cur.x)*(p.y-cur.y)/(prev.y-cur.y)+cur.x)inside=!inside;
                prev=cur;
            }
        }
        return inside;
    }
    ComPtr<ID2D1PathGeometry> geometry(Graphics& g)const{
        ComPtr<ID2D1PathGeometry> path;
        ComPtr<ID2D1GeometrySink> sink;
        graphicsCheck(g.factory->CreatePathGeometry(&path));
        graphicsCheck(path->Open(&sink));
        sink->SetFillMode(D2D1_FILL_MODE_ALTERNATE);
        for(const auto& ring:rings){
            sink->BeginFigure(ring.front(),D2D1_FIGURE_BEGIN_FILLED);
            sink->AddLines(ring.data()+1,UINT32(ring.size()-1));
            sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        }
        graphicsCheck(sink->Close());
        return path;
    }
};
struct Atlas {
    map<Str,Land> land;
    map<Str,Str> aliases;
    Atlas(){
        auto module=GetModuleHandleW(nullptr);
        auto res=FindResourceW(module,MAKEINTRESOURCEW(IDR_WORLD),RT_RCDATA);
        auto p=res?static_cast<const BYTE*>(LockResource(LoadResource(module,res))):nullptr;
        if(!p)throw std::runtime_error("World map missing");
        auto end=p+SizeofResource(module,res);
        auto take=[&](int n){
            if(n<0||end-p<n)throw std::runtime_error("Truncated map");
            auto begin=p;p+=n;return begin;
        };
        auto word=[&](){auto b=take(2);return int(b[0])+256*int(b[1]);};
        auto text=[&](){int n=word();return wide(std::string(reinterpret_cast<const char*>(take(n)),n));};
        auto point=[&](){double lng=word()*(360./65535)-180;return projectEarth(lng,word()*(180./65535)-90);};
        if(std::memcmp(take(4),"LPM1",4)!=0)throw std::runtime_error("Unknown map version");
        for(int units=word();units>0;--units){
            Str code=text();
            auto& r=land[code];
            r.zh=text();r.en=text();r.label=point();
            if(code!=L"--"){
                for(const auto& alias:{code,r.zh,r.en})if(!alias.empty())aliases[lower(alias)]=code;
            }
            float l=501,t=251,right=-501,bottom=-251;
            r.rings.resize(word());
            for(auto& ring:r.rings){
                int n=word();
                if(n<3)throw std::runtime_error("Invalid map ring");
                ring.reserve(n);
                while(n--){
                    auto q=point();
                    l=std::min(l,q.x);t=std::min(t,q.y);right=std::max(right,q.x);bottom=std::max(bottom,q.y);
                    ring.push_back(q);
                }
            }
            r.bounds={l,t,right-l,bottom-t};
        }
        if(p!=end)throw std::runtime_error("Invalid map length");
    }
    Str resolve(const Str& value)const{
        auto it=aliases.find(lower(trim(value)));
        return it==aliases.end()?Str{}:it->second;
    }
};
inline const Atlas& atlas(){static const Atlas instance;return instance;}
inline const vector<Str> mapMetrics={L"观测连接",L"当前连接",L"TCP 下载",L"TCP 上传"};
struct PlaceData {
    Stats stats;
    i64 live=0;
    i64 value(int metric)const{
        if(metric==0)return stats[Connections];
        if(metric==1)return live;
        if(!stats[Measured])return -1;
        return stats[metric==2?Download:Upload];
    }
    Str label(int metric,bool bits)const{
        i64 n=value(metric);
        return n<0?L"—":metric>=2?bytes(n,bits):number(n);
    }
    void add(const PlaceData& row){stats+=row.stats;live+=row.live;}
};
// A single filtered set backs the table, CSV export, and the map. Non-geographic
// entries keep their own names, and never participate in the map color scale.
struct PlaceDataSet {
    map<Str,PlaceData> rows;
    PlaceData mapped,other;
    int count=0;
    PlaceDataSet(const View& v,const Network& net,const Str& search){
        const auto& geo=atlas();
        auto term=lower(trim(search));
        // A code such as US should not also select Australia and Russia.
        Str exact=term.size()==2?geo.resolve(term):Str{};
        auto add=[&](const Str& name,const PlaceData& data){
            Str code=geo.resolve(name);
            Str key=code.empty()?name:code;
            if(!exact.empty()){
                if(code!=exact)return;
            } else if(!term.empty()){
                auto names=name+L" "+regionLabel(key);
                if(!code.empty()){
                    auto& r=geo.land.at(code);
                    names+=L" "+r.zh+L" "+r.en;
                }
                if(lower(names).find(term)==Str::npos)return;
            }
            bool first=!rows.contains(key);
            rows[key].add(data);
            if(!code.empty()){
                mapped.add(data);
                if(first)++count;
            } else other.add(data);
        };
        for(auto& [name,s]:v.places)add(name,{s,0});
        auto live=net.live.find(Places);
        if(live!=net.live.end())for(auto& [name,n]:live->second)add(name,{{},n});
    }
    bool mappedRow(const Str& key)const{return key!=L"--"&&atlas().land.contains(key);}
    vector<Str> ranking(int metric)const{
        vector<Str> result;
        for(auto& [code,e]:rows)if(mappedRow(code)&&e.value(metric)>0)result.push_back(code);
        std::stable_sort(result.begin(),result.end(),[&](const Str& a,const Str& b){
            return rows.at(a).value(metric)>rows.at(b).value(metric);
        });
        return result;
    }
};

struct WorldView {
    int metric=0;
    Str pinned;
    Box area{};
    float zoom=1;
    XY center{};
    vector<std::pair<Box,Str>> labels;
    vector<Str> order;
    map<Str,ComPtr<ID2D1PathGeometry>> shapes;
    float scale()const{return std::min((area.w-20)/1000,(area.h-18)/488)*zoom;}
    XY screen(XY p)const{return {area.cx()+(p.x-center.x)*scale(),area.cy()+(p.y-center.y)*scale()};}
    XY world(float x,float y)const{return {center.x+(x-area.cx())/scale(),center.y+(y-area.cy())/scale()};}
    void clamp(){
        float maxX=std::max(0.f,500-(area.w-20)/2/scale()),maxY=std::max(0.f,244-(area.h-18)/2/scale());
        center.x=std::clamp(center.x,-maxX,maxX);center.y=std::clamp(center.y,-maxY,maxY);
    }
    void reset(){zoom=1;center={};pinned.clear();labels.clear();}
    void scaleAt(float x,float y,int direction){
        if(area.w<=20||area.h<=18)return;
        auto from=world(x,y);
        zoom=std::clamp(direction>0?zoom*1.5f:zoom/1.5f,1.f,12.f);
        auto to=world(x,y);
        center.x+=from.x-to.x;center.y+=from.y-to.y;clamp();
        labels.clear();
    }
    void move(float dx,float dy){
        center.x-=dx/scale();center.y-=dy/scale();clamp();
        labels.clear();
    }
    Str pick(float x,float y)const{
        if(!area.has(x,y))return {};
        for(const auto& [b,code]:labels)if(b.has(x,y))return code;
        float dist=9;
        Str close;
        for(const auto& code:order){
            XY p=screen(atlas().land.at(code).label);
            float d=std::hypot(x-p.x,y-p.y);
            if(d<dist){dist=d;close=code;}
        }
        if(!close.empty())return close;
        auto p=world(x,y);
        for(auto& [code,r]:atlas().land)if(code!=L"--"&&r.contains(p))return code;
        return {};
    }
    void step(int direction){
        if(order.empty())return;
        auto it=std::find(order.begin(),order.end(),pinned);
        int n=int(order.size());
        int i=it==order.end()?(direction>0?0:n-1):(int(it-order.begin())+direction+n)%n;
        pinned=order[i];
        if(zoom>1){center=atlas().land.at(pinned).label;clamp();}
    }
};
} // namespace lp
