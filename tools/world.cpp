// One-off conversion of Natural Earth's 50m map units. Requires SQLite JSON1
// in the build tool only. The desktop app reads a compact offline resource.
#include "store.hpp"
#include <iostream>
using namespace lp;
using Point16=std::pair<uint16_t,uint16_t>;
using Ring=vector<Point16>;
struct Unit {
    Str zh,en;
    Point16 label{};
    size_t score=0;
    vector<Ring> rings;
};
static Point16 point(double x,double y) {
    if(!(x>=-180&&x<=180&&y>=-90&&y<=90))throw std::runtime_error("Invalid coordinates");
    return {uint16_t(std::lround((x+180)*65535/360)),uint16_t(std::lround((y+90)*65535/180))};
}
static void convert(sqlite3* db) {
    std::ifstream input("build/ne_50m_admin_0_map_units.geojson",std::ios::binary);
    if(!input)throw std::runtime_error("GeoJSON file missing");
    std::string json((std::istreambuf_iterator<char>(input)),{});
    map<Str,Unit> regions;
    Query features(db,R"(
        SELECT json_extract(value,'$.properties.ISO_A2_EH'),json_extract(value,'$.properties.GU_A3'),
               json_extract(value,'$.properties.NAME_ZH'),json_extract(value,'$.properties.NAME'),
               json_extract(value,'$.properties.LABEL_X'),json_extract(value,'$.properties.LABEL_Y'),
               json_extract(value,'$.geometry.type'),json_extract(value,'$.geometry.coordinates')
        FROM json_each(?1,'$.features'))");
    features.bind(1,wide(json));
    while(features.row()){
        auto code=features.str(0),id=features.str(1);
        if(id==L"SOL")code=L"SO";
        if(id==L"CYN")code=L"CY";
        if(id==L"NJM")code=L"SJ";
        if(code.size()!=2)code=L"--"; // neutral land, no matching ISO code
        auto& unit=regions[code];
        auto coordinates=features.str(7);
        if(features.str(6)==L"Polygon")coordinates=L"["+coordinates+L"]";
        else if(features.str(6)!=L"MultiPolygon")throw std::runtime_error("Non-polygon feature");
        if(coordinates.size()>unit.score) {
            unit.score=coordinates.size();
            unit.zh=features.str(2);unit.en=features.str(3);
            unit.label=point(std::stod(features.str(4)),std::stod(features.str(5)));
        }
        Query points(db,R"(
            SELECT pt.key,json_extract(pt.value,'$[0]'),json_extract(pt.value,'$[1]')
            FROM json_each(?1) AS poly, json_each(poly.value) AS ring, json_each(ring.value) AS pt)");
        points.bind(1,coordinates);
        while(points.row()) {
            if(points.num()==0)unit.rings.emplace_back();
            auto& ring=unit.rings.back();
            auto p=point(std::stod(points.str(1)),std::stod(points.str(2)));
            if(ring.empty()||ring.back()!=p)ring.push_back(p);
        }
    }
    // Group multipart reporting regions under one label and an interior marker.
    auto label=[&](Str code,Str zh,Str en,double lng,double lat){
        auto& u=regions.at(code);u.zh=zh;u.en=en;u.label=point(lng,lat);
    };
    label(L"CN",L"中国",L"China",104,35);label(L"GB",L"英国",L"United Kingdom",-2,54);
    label(L"TW",L"台湾",L"Taiwan",120.94,23.65);label(L"KR",L"韩国",L"South Korea",127.8,36.4);
    label(L"BE",L"比利时",L"Belgium",4.6,50.7);label(L"BA",L"波黑",L"Bosnia and Herzegovina",17.9,44);
    label(L"PS",L"巴勒斯坦",L"Palestine",35.25,32.2);label(L"RU",L"俄罗斯",L"Russia",92,61);
    label(L"AG",L"安提瓜和巴布达",L"Antigua and Barbuda",-61.8,17.1);
    label(L"RS",L"塞尔维亚",L"Serbia",20.8,44.3);label(L"SJ",L"斯瓦尔巴和扬马延",L"Svalbard and Jan Mayen",18,78.5);
    label(L"NZ",L"新西兰",L"New Zealand",175.5,-39.2);
    if(regions.size()!=248)throw std::runtime_error("Unexpected number of map units");
    std::ofstream out("assets/world.bin",std::ios::binary);
    out.exceptions(std::ios_base::badbit|std::ios_base::failbit);
    auto word=[&](size_t n){if(n>65535)throw std::runtime_error("Field too large");out.put(char(n&255));out.put(char(n>>8));};
    auto coords=[&](Point16 p){word(p.first);word(p.second);};
    auto text=[&](Str s){auto bytes=utf8(s);word(bytes.size());out.write(bytes.data(),bytes.size());};
    out.write("LPM1",4);word(regions.size());
    size_t total=0;
    for(auto& [code,unit]:regions) {
        text(code);text(unit.zh);text(unit.en);coords(unit.label);
        for(auto& r:unit.rings)if(r.size()>1&&r.front()==r.back())r.pop_back();
        std::erase_if(unit.rings,[](const Ring& r){return r.size()<3;});
        if(unit.rings.empty())throw std::runtime_error("Missing geometry");
        word(unit.rings.size());
        for(auto& r:unit.rings){word(r.size());for(auto p:r)coords(p);total+=r.size();}
    }
    out.close();
    std::cout<<regions.size()<<" map units, "<<total<<" points\n";
}
int main(){
    sqlite3* db=nullptr;
    if(sqlite3_open16(L":memory:",&db)!=0)return 1;
    int status=0;
    try{convert(db);}catch(const std::exception& e){std::cerr<<e.what()<<"\n";status=1;}
    sqlite3_close_v2(db);return status;
}
