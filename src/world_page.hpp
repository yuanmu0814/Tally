#pragma once
#include "ui.hpp"
namespace lp {

inline void Screen::placeMode(Box b){
    segment({b.x,b.y+3,176,33},{L"世界地图",L"列表"},a.options.worldMap?0:1,PlaceMode);
    float mid=std::min(358.f,b.w-414);
    if(u.mapOpen())segment({b.x+(b.w-mid)/2-7,b.y+3,mid,33},mapMetrics,u.world.metric,PlaceMetric);
    else c.text({b.x+180,b.y+3,b.w-364,33},L"TCP 连接 · 离线地区分类",15,muted,500,Center);
    bool filter=!u.search.empty();
    if(filter)button({b.right()-182,b.y+3,54,33},L"清除",{RemoveFilter});
    float sw=filter?120:172;
    button({b.right()-sw,b.y+3,sw,33},filter?u.search:L"筛选地区",{Find},Search);
}

inline Color intensity(int metric,double t){
    const Color start[]={0x7dd9ff,0x71e4cf,0x76dbff,0xcab2ff};
    const Color middle[]={0x258cf9,0x14bca1,0x0caad1,0xa278f2};
    const Color end[]={0x3845d6,0x006e75,0x004dc3,0x6435d2};
    Color first=dark?mix(start[metric],0x1b3452,.58):start[metric];
    Color peak=dark?mix(end[metric],white,.23):end[metric];
    return t<=.5?mix(first,middle[metric],2*t):mix(middle[metric],peak,2*t-1);
}
inline bool overlap(Box a,Box b){
    return a.x<b.right()&&a.right()>b.x&&a.y<b.bottom()&&a.bottom()>b.y;
}
inline void Screen::worldMap(Box b){
    auto& map=u.world;
    int metric=map.metric;
    Box area{b.x,b.y+52,b.w,b.h-168};
    map.area=area;map.clamp();map.labels.clear();
    u.lastPage=u.pageIndex=0;
    const auto& geo=atlas();
    PlaceDataSet data(v,a.network,u.search);
    map.order=data.ranking(metric);
    auto value=[&](const Str& code)->i64 {
        auto it=data.rows.find(code);
        return it==data.rows.end()?-1:it->second.value(metric);
    };
    i64 peak=map.order.empty()?0:value(map.order.front());
    auto ratio=[&](i64 n){return std::log1p(double(n))/std::log1p(double(std::max<i64>(1,peak)));};
    Color ocean=dark?0x151f2d:0xf1f7fd;
    Color land=dark?0x384657:0xd2dfed;
    Color edge=dark?0x1a2634:0xffffff;
    Color grid=dark?0x1f2b3a:0xe4eef8;
    Color floating=dark?0x2b3544:0xffffff;
    Color accent=intensity(metric,.82);
    auto fill=[&](const Str& code) {
        i64 n=value(code);
        if(n>0)return intensity(metric,ratio(n));
        return n==0?mix(land,intensity(metric,0),.38):land;
    };
    float scale=map.scale();
    auto origin=map.screen({0,0});
    Box zoom{area.x+14,area.y+14,34,101};
    Box key{area.x+14,area.bottom()-43,173,29};
    hit(area,{MapClick});
    // Place labels in rank order, keeping the highest values legible even in
    // dense areas. Dots remain selectable when their labels do not fit.
    vector<Str> priority=map.order;
    if(!map.pinned.empty()&&geo.land.contains(map.pinned)){
        std::erase(priority,map.pinned);priority.insert(priority.begin(),map.pinned);
    }
    vector<Box> taken={zoom.pad(-6),key.pad(-6)};
    int cap=area.w>=1100?8:area.h>=410?6:4;
    auto caption=[&](const Str& code){
        const auto& name=geo.land.at(code).zh;
        return name.size()<=5?name:code;
    };
    auto textValue=[&](const Str& code){
        auto it=data.rows.find(code);
        return it!=data.rows.end()?it->second.label(metric,u.bits):Str(L"—");
    };
    for(const auto& code:priority) {
        if(int(map.labels.size())>=cap)break;
        auto p=map.screen(geo.land.at(code).label);
        if(!area.pad(6).has(p.x,p.y))continue;
        float w=std::ceil(c.width(caption(code),12.5f,550)+c.width(textValue(code),13,600))+28;
        constexpr float h=27;
        for(XY off:vector<XY>{{-w/2,-h-12},{12,-h/2},{-w-12,-h/2},{-w/2,12},
                              {14,-h-20},{-w-14,-h-20},{15,18},{-w-15,18},{-w/2,-h-45},{-w/2,45}}) {
            Box box{p.x+off.x,p.y+off.y,w,h};
            if(!area.pad(8).has(box.x,box.y)||!area.pad(8).has(box.right(),box.bottom()))continue;
            if(std::any_of(taken.begin(),taken.end(),[&](Box obstacle){return overlap(obstacle,box);}))continue;
            bool blocks=false;
            for(int j=0;j<std::min(cap,int(priority.size()));++j){
                auto a=map.screen(geo.land.at(priority[j]).label);
                if(box.pad(-7).has(a.x,a.y)){blocks=true;break;}
            }
            if(blocks)continue;
            taken.push_back(box.pad(-5));map.labels.emplace_back(box,code);break;
        }
    }
    Str over=zoom.pad(-2).has(mx,my)||key.has(mx,my)?L"":map.pick(mx,my);
    Str selected=map.pinned.empty()?over:map.pinned;
    if(!geo.land.contains(selected))selected.clear();

    c.fill(area,ocean,15);
    // Clip after zooming. Use the same projected vertices for picking and
    // rendering. Geometries are device-independent, shared with PNG export.
    if(map.shapes.empty()){
        decltype(map.shapes) paths;
        for(auto& [code,r]:geo.land)paths.emplace(code,r.geometry(c.g));
        map.shapes=std::move(paths);
    }
    D2D1_MATRIX_3X2_F old;
    c.rt->GetTransform(&old);
    c.rt->PushAxisAlignedClip(area.rect(),D2D1_ANTIALIAS_MODE_ALIASED);
    c.rt->SetTransform(D2D1::Matrix3x2F(scale,0,0,scale,origin.x,origin.y));
    for(int lat=-60;lat<=60;lat+=30){
        auto p=projectEarth(180,lat);
        c.rule(-p.x,p.y,p.x,p.y,grid,(lat?.75f:1.1f)/scale);
    }
    for(int lng=-150;lng<=150;lng+=30){
        vector<XY> arc;
        for(int lat=-90;lat<=90;lat+=3)arc.push_back(projectEarth(lng,lat));
        c.path(arc,grid,.75f/scale);
    }
    for(const auto& [code,path]:map.shapes){
        auto& r=geo.land.at(code);
        auto p=map.screen({r.bounds.x,r.bounds.y});
        if(!overlap(area,{p.x,p.y,r.bounds.w*scale,r.bounds.h*scale}))continue;
        c.rt->FillGeometry(path.Get(),c.color(fill(code)));
        c.rt->DrawGeometry(path.Get(),c.color(edge),.74f/scale,c.g.round.Get());
    }
    if(!selected.empty()){
        auto* shape=map.shapes.at(selected).Get();
        if(value(selected)<=0)c.rt->FillGeometry(shape,c.color(mix(land,accent,.21)));
        c.rt->DrawGeometry(shape,c.color(dark?0xb9ddff:0x183989),1.6f/scale,c.g.round.Get());
    }
    c.rt->SetTransform(old);
    for(auto& [box,code]:map.labels){
        auto p=map.screen(geo.land.at(code).label);
        c.rule(p.x,p.y,std::clamp(p.x,box.x+8,box.right()-8),std::clamp(p.y,box.y+5,box.bottom()-5),mix(ink,accent,.48),1.15f);
    }
    for(auto it=priority.rbegin();it!=priority.rend();++it){
        auto p=map.screen(geo.land.at(*it).label);
        if(!area.has(p.x,p.y))continue;
        float r=*it==selected?5.8f:3.9f;
        c.dot(p.x,p.y,r+4.5f,accent,.20f);
        c.dot(p.x,p.y,r+1.65f,white);
        c.dot(p.x,p.y,r,value(*it)>0?fill(*it):accent);
    }
    for(auto& [box,code]:map.labels){
        bool active=code==selected;
        c.fill({box.x,box.y+2,box.w,box.h+1},0x122c57,8,.095f);
        c.fill({box.x,box.y,box.w,box.h+1},0x122c57,8,.06f);
        c.fill(box,active?primary:floating,8);
        c.text({box.x+10,box.y,box.w-20,box.h},caption(code),12.5f,active?white:ink,550);
        c.text({box.x+10,box.y,box.w-20,box.h},textValue(code),13,active?white:blue,600,End);
    }
    c.rt->PopAxisAlignedClip();
    if(increasedContrast)c.border(area,line,15);
    if(!over.empty()&&map.pinned.empty()&&
       std::none_of(map.labels.begin(),map.labels.end(),[&](auto& tag){return tag.second==over;})){
        tip=geo.land.at(over).zh+L"  ·  "+over+L"     "+mapMetrics[metric]+L"  "+textValue(over);
    }

    // Native-scale overlays remain readable at every zoom level.
    c.fill({zoom.x,zoom.y+2,zoom.w,zoom.h},0x091b35,10,.09f);
    c.fill(zoom,floating,10);
    for(int i=0;i<3;++i) {
        Box r{zoom.x,zoom.y+i*34,34,33};
        if(i)c.rule(r.x+6,r.y-.5f,r.right()-6,r.y-.5f,line);
        bool hover=hit(r,i==2?Action{MapReset}:Action{MapZoom,i==0?1:-1},
                       i==0?L"放大地图":i==1?L"缩小地图":L"恢复世界地图");
        Color color=hover?blue:(i==1&&map.zoom<=1)||(i==0&&map.zoom>=12)?muted:ink;
        if(i==2)c.icon(Refresh,r.cx()-8,r.cy()-8,16,color);
        else{
            c.rule(r.cx()-5,r.cy(),r.cx()+5,r.cy(),color,1.6f);
            if(!i)c.rule(r.cx(),r.cy()-5,r.cx(),r.cy()+5,color,1.6f);
        }
    }
    c.fill(key,floating,9,.96f);
    c.text({key.x+10,key.y,25,key.h},L"少",12,muted);
    for(int j=0;j<=6;++j)c.fill({key.x+29+j*17,key.y+9,15,11},intensity(metric,j/6.),2);
    c.text({key.right()-25,key.y,23,key.h},L"多",12,muted);
    hit(key,{},L"对数色阶，按当前指标的最大值缩放");
    if(!peak&&map.pinned.empty()) {
        Str msg=!u.search.empty()&&!data.count?L"没有匹配的地图地区":
            !a.options.tcp||!a.options.network?L"可在设置中开启 TCP 连接分类":
            metric>=2&&data.mapped.value(metric)<0?L"暂无可测流量，请检查 TCP 扩展统计":
            metric==1?L"当前没有可定位的 TCP 连接":metric>=2?L"所选时段的实测流量为零":L"所选时段暂无可定位的连接";
        Box notice{area.cx()-169,area.cy()-21,338,42};
        c.fill(notice,floating,13,.96f);c.text(notice,msg,14,ink,500,Center);
    }

    float y=area.bottom()+12;
    PlaceData detail;
    if(selected.empty())detail=data.mapped;
    else if(data.rows.contains(selected))detail=data.rows.at(selected);
    float left=std::min(211.f,b.w*.24f),step=(b.w-left)/4;
    Str name=selected.empty()?Str(L"已定位地区"):geo.land.at(selected).zh+L"  ·  "+selected;
    c.text({b.x,y,left-12,34},name,17,ink,600);
    if(!map.pinned.empty()){
        if(hit({b.x,y+33,left-10,26},{MapClick,1}))c.fill({b.x,y+57,87,1},blue);
        c.text({b.x,y+33,left-12,26},L"已固定  ·  取消固定",13,blue,500);
    } else c.text({b.x,y+33,left-12,26},selected.empty()?number(data.count)+L" 个国家和地区":L"单击固定此地区",13,muted);
    for(int i=0;i<4;++i){
        float x=b.x+left+i*step;
        c.rule(x,y+6,x,y+53,line);
        c.text({x+17,y,step-20,23},mapMetrics[i]+(i==1?L" · 实时":L""),13,i==metric?blue:muted,500);
        Str val=detail.label(i,u.bits);
        float size=std::min(24.f,step*.159f);
        if(c.width(val,size,600)>step-21)size=18;
        c.text({x+16,y+21,step-19,40},val,size,detail.value(i)<0?muted:ink,600);
    }
    Str foot=L"地区由离线 IP 库估算";
    if(data.other.stats[Connections]||data.other.live)
        foot+=L"  ·  另有 "+number(data.other.stats[Connections])+L" 次观测、"+number(data.other.live)+L" 个当前连接仅在列表显示";
    if(metric==1)foot=L"当前连接按实时数据绘制，不受日期范围影响。"+(data.other.live?L"另有 "+number(data.other.live)+L" 个连接仅在列表显示。":Str{});
    if(metric>=2)foot=L"流量仅统计可测的 TCP 连接。横线表示没有测量值。";
    c.text({b.x,b.bottom()-32,b.w-243,31},foot,12.5f,muted);
    c.text({b.right()-239,b.bottom()-32,239,31},L"滚轮缩放   ·   拖动平移   ·   双击复位",12.5f,muted,400,End);
}
} // namespace lp
