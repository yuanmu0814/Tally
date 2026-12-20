#pragma once
#include "pages.hpp"
namespace lp {
inline std::string quoteCsv(Str s) {
    if(!s.empty()&&(s[0]==L'='||s[0]==L'+'||s[0]==L'-'||s[0]==L'@'||s[0]==L'\t'||s[0]==L'\r'))s.insert(0,L"'");
    for(size_t i=0;(i=s.find(L'"',i))!=Str::npos;i+=2)s.insert(i,1,L'"');
    return "\""+utf8(s)+"\"";
}
inline void writeCsv(std::ostream& out,const UI& ui){
    const auto& v=ui.v;
    out<<"\xef\xbb\xbf";
    auto row=[&](const vector<Str>& cells){
        for(size_t i=0;i<cells.size();++i){if(i)out<<',';out<<quoteCsv(cells[i]);}
        out<<"\r\n";
    };
    auto full=[&](const Str& key,const Stats& s) {
        row({key,to_wstring(s[Keys]),to_wstring(s.clicks()),to_wstring(s[Combos]),to_wstring(s[Wheel]),
             to_wstring(s[Pixels]),to_wstring(s[Millimeters]),to_wstring(s[Download]),to_wstring(s[Upload]),
             to_wstring(s.up()),to_wstring(s[Active]),to_wstring(s[Idle]),to_wstring(s[Running])});
    };
    auto header=[&](Str label){
        row({label,L"按键",L"点击",L"组合键",L"滑轮格数",L"移动像素",L"估算毫米",L"下载字节",L"上传字节",
             L"在线毫秒",L"活跃毫秒",L"空闲毫秒",L"窗口运行毫秒"});
    };
    int page=ui.page,sub=ui.sub;
    if(page==Input&&(sub==0||sub==4)){
        row({L"应用筛选",sub==0?L"键名":L"组合键",L"次数"});
        for(auto& [code,n]:sub==0?v.keys:v.combos)
            row({ui.appFilter.empty()?L"全部":ui.appFilter,sub==0?keyName(code):shortcutName(code),to_wstring(n)});
    } else if(page==Input&&sub==1) {
        Stats s=v.sum;
        if(!ui.appFilter.empty())s=v.apps.count(ui.appFilter)?v.apps.at(ui.appFilter):Stats{};
        row({L"应用筛选",L"类型",L"列(从 0 起)",L"行(从 0 起)",L"数量",L"分区"});
        Str filter=ui.appFilter.empty()?L"全部":ui.appFilter;
        Str names[]={L"左键",L"右键",L"中键",L"侧键1",L"侧键2",L"滑轮格数",L"像素",L"估算毫米"};
        for(int i=0;i<8;++i)row({filter,names[i],L"",L"",to_wstring(s[Left+i]),L""});
        auto size=gridSize();
        for(auto& [cell,n]:v.heat)
            row({filter,L"热区",to_wstring(cell%gridW),to_wstring(cell/gridW),to_wstring(n),size});
    } else if(page==Internet&&sub==2){
        row({L"本地时间",L"下载字节/秒",L"上传字节/秒"});
        int index=0;
        for(auto& p:ui.a.network.speeds)if(index++>=int(ui.a.network.speeds.size())-ui.liveSpan)
            row({p.time,to_wstring(p.down),to_wstring(p.up)});
    } else if(page==Internet) {
        auto t=ui.table();
        for(auto& title:t.headers)if(title.find(L"下载")!=Str::npos||title.find(L"上传")!=Str::npos||title==L"总计")title+=L"（字节）";
        row(t.headers);
        for(auto& r:t.rows){
            vector<Str> cells;
            for(auto& cell:r.cells)cells.push_back(cell.text==L"—"?L"":cell.numeric?to_wstring(cell.n):cell.text);
            row(cells);
        }
    } else if(page==Storage){
        header(L"快照保存时间");
        for(auto& m:v.marks)full(m.time,m.data);
    } else if(page==Uptime&&sub==1) {
        row({L"推算开机时间",L"最长观测运行毫秒"});
        for(auto& b:v.boots)if(monthStart(b.day)==ui.calendar)row({b.time,to_wstring(b.longest)});
    } else if(page==Uptime&&sub==3){
        row({L"应用",L"时间段",L"活跃毫秒"});
        for(auto& [app,parts]:v.activity)for(auto& [at,data]:parts)
            row({app,v.range.days()==1?date(v.range.a)+L" "+two(at)+L":00":date(at),to_wstring(data[Active])});
    } else if((page==Input||page==Uptime)&&sub==2) {
        header(L"应用");
        for(auto& entry:ui.table().rows) {
            auto name=entry.cells.front().text;
            full(name,v.apps.at(name));
        }
    } else {
        bool hour=v.range.days()==1;
        header(hour?L"小时":L"日期");
        for(auto& [k,data]:hour?v.hours:v.days)full(hour?date(v.range.a)+L" "+two(k)+L":00":date(k),data);
    }
    out.flush();
    if(!out)throw std::runtime_error("CSV write failed");
}
} // namespace lp
