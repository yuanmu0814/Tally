#pragma once
#include "draw.hpp"

namespace lp {
// A five-stroke pulse at app-icon sizes. The welcome view expands the motif
// into a ribbon. Neither drawing represents measured activity.
inline void pulseMark(Canvas& c,Box b) {
    c.blend(b,0x12adff,0x5442e9,b.w*.242f,true);
    c.border(b,0xffffff,b.w*.242f,.55f);
    float t=b.w/36;
    constexpr float heights[]={7,15,24,12,6};
    for(int i=0;i<5;++i) {
        float x=b.cx()+(i-2)*5.25f*t,len=heights[i]*t/2;
        c.fill({x-1.55f*t,b.cy()-len,t*3.1f,len*2},white,1.55f*t);
    }
}
inline void pulseRibbon(Canvas& c,Box b,bool small=false) {
    int count=small?20:68,steps=small?70:280;
    const float pi=3.14159265f;
    vector<D2D1_POINT_2F> points(steps+1);
    for(int j=0;j<count;++j){
        float t=float(j)/(count-1);
        Color a=mix(0x12b9e8,0x1370fc,t);
        Color z=mix(0x4f40ee,0xb472ed,t);
        float alpha=small?.82f:.38f+.40f*std::pow(std::abs(2*t-1),2.f);
        auto brush=c.fade({b.x+b.w*.15f,b.cy()},{b.x+b.w*.85f,b.cy()},a,z,alpha,alpha);
        for(int k=0;k<=steps;++k){
            float x=float(k)/steps;
            float f=x-.5f;
            float env=std::pow(std::max(0.f,std::sin(pi*x)),2.5f);
            float a1=std::sin((f*4.1f+.34f*t-.19f)*2*pi)*.18f;
            float a2=std::cos((f*2.31f-.29f*t+.12f)*2*pi)*.30f;
            float wave=env*(a1+a2+(.5f-t)*.2f);
            points[k]={b.x+x*b.w,b.cy()-wave*b.h};
        }
        c.path(points,0,small?.75f:1.12f,false,1,brush.Get());
    }
}
inline void desktopGlyph(Canvas& c,Box r){
    float m=r.w/112;
    c.fill({r.cx()-9*m,r.bottom()-16*m,18*m,14*m},dark?0x898990:0xc0c2cc,2*m);
    c.fill({r.cx()-18*m,r.bottom()-3*m,36*m,3*m},dark?0xbdbdc6:0xa9aab3,1.5f*m);
    r.h-=13*m;
    c.fill(r,0x151519,6*m);
    auto screen=r.pad(3.3f*m);
    c.blend(screen,0x6ee4fa,0x6b58ee,3*m,true);
    c.rt->PushAxisAlignedClip(screen.rect(),D2D1_ANTIALIAS_MODE_ALIASED);
    for(int i=0;i<5;++i){
        vector<D2D1_POINT_2F> path;
        for(int k=0;k<=80;++k){
            float t=k/80.f;
            float v=.43f+i*.135f-.34f*std::sin(t*5.7f-i*.42f-2.6f);
            path.push_back({screen.x+screen.w*t,screen.y+v*screen.h});
        }
        path.push_back({screen.right(),screen.bottom()});path.push_back({screen.x,screen.bottom()});
        auto gradient=c.fade({screen.x,screen.y},{screen.right(),screen.bottom()},
            mix(0xaaa2ff,0x1354cf,i*.24),mix(0x2859e1,0x201376,i*.24));
        c.path(path,0,1,true,1,gradient.Get());
    }
    c.rt->PopAxisAlignedClip();
    c.border(screen,0x16161c,3*m,.85f*m);
}
} // namespace lp
