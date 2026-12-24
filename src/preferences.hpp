#pragma once
#include "ui.hpp"
namespace lp {
inline void Screen::settings(Box b) {
    auto& o=a.options;
    auto column=[&](int side,Str title,Icon ic,int rows,auto draw) {
        float width=(b.w-gap)/2;
        Box pane{b.x+(gap+width)*side,b.y,width,b.h};
        c.card(pane);
        c.icon(ic,pane.x+20,pane.y+19,21,blue);
        c.text({pane.x+51,pane.y,width-70,58},title,16,ink,600);
        float rowH=std::min(99.f,(pane.h-70)/rows),y=pane.y+58;
        auto row=[&](Str label,Str desc,int setting,Action action=Action{},Str value=Str()) {
            c.rule(pane.x+20,y,pane.right()-20,y,line);
            bool toggle=value.empty();
            float cy=y+rowH/2;
            float avail=pane.w-(toggle?97:155);
            c.text({pane.x+20,cy-24,avail,24},label,14,ink,500);
            c.text({pane.x+20,cy+1,avail,23},desc,12.5f,muted);
            if(float(desc.size()*13)>avail)hit({pane.x+20,cy,avail,26},{},desc);
            if(toggle) {
                if(setting<0){
                    bool main=setting==-1;
                    Action change{main?AutoRun:AdminRun};
                    if(u.loginPending||u.startup.task==login::Task::Unknown){
                        button({pane.right()-61,cy-14,42,28},u.loginPending?L"…":L"重试",u.loginPending?Action{}:change);
                    }else switcher(pane.right()-59,cy-11,main?u.startup.enabled():u.startup.adminSelected(),change);
                }
                else switcher(pane.right()-59,cy-11,option(o,setting),{Option,setting});
            } else button({pane.right()-124,cy-16,104,32},value,action,None,false,action.cmd==SnapshotInterval||action.cmd==ClearData);
            y+=rowH;
        };
        draw(row);
    };
    if(u.sub==0){
        const auto& state=u.startup;
        Str summary=state.admin()?L"当前用户 · 管理员权限":state.normal?L"当前用户 · 普通权限":L"已关闭 · 手动启动";
        Str privilege=state.admin()?(u.adminProcess?L"当前已用管理员权限运行":L"下次登录以管理员权限运行"):
                                    L"用于 TCP 扩展流量统计";
        if(state.blocked&&!state.enabled())summary=L"Windows 已阻止普通自启";
        if(state.task==login::Task::Disabled&&!state.enabled())summary=L"管理员任务已停用或程序缺失";
        if(state.occupied&&!state.enabled())summary=L"启动项指向其他程序";
        if(state.normal&&state.admin()){summary=L"普通与管理员自启同时存在";privilege=L"开启后仅保留管理员任务";}
        if(state.task==login::Task::Other)privilege=L"同名任务与当前安装不符";
        if(state.task==login::Task::Unknown){summary=L"无法读取，点击重试";privilege=state.issue;}
        if(u.loginPending)privilege=L"正在更新 Windows 登录任务…";
        column(0,L"启动与外观",Settings,5,[&](auto row){
            row(L"登录 Windows 时启动",summary,-1);
            row(L"以管理员身份自启",privilege,-2);
            row(L"启动时缩至托盘",L"首次启动始终显示主窗口",OptHidden);
            row(L"关闭窗口时保留托盘",L"在托盘图标上右键可暂停或退出",OptTray);
            row(L"图表动画",u.windowMotion?L"实时滚动，纵轴随峰值平滑调整":L"Windows 已关闭动画",OptMotion);
        });
        column(1,L"统计偏好",Clock,4,[&](auto row){
            row(L"空闲判定",L"连续无输入多久后转为空闲",0,{IdleDelay},to_wstring(o.idleMinutes)+L" 分钟");
            row(L"屏幕像素密度",L"用于估算之后的光标移动距离",0,{Ppi},to_wstring(o.ppi)+L" PPI");
            row(L"自动保存本地快照",o.snapshotHours?L"定时和退出时归档新增统计":L"仅手动保存快照",0,
                {SnapshotInterval,-1},snapshotLabels[snapshotIndex(o.snapshotHours)]);
            row(L"退出 "+Str(productName),L"保存统计并停止后台运行",0,{Quit},L"退出程序");
        });
    } else if(u.sub==1){
        column(0,L"统计项目",ChartIcon,5,[&](auto row){
            row(L"键盘次数",L"统计物理按下次数，忽略按住自动重复",OptKeyboard);
            row(L"鼠标活动",L"统计点击、滚轮和光标移动距离",OptMouse);
            row(L"网络流量",L"读取网卡的累计收发字节数",OptNetwork);
            row(L"在线与空闲时长",L"只累计程序统计期间的清醒时间",OptTime);
            row(L"按应用统计",L"保存进程文件名及汇总值，不读取窗口标题",OptApp);
        });
        column(1,L"细分与排除",Lock,5,[&](auto row){
            row(L"键盘热力图",L"按天保存各键次数，不保存文本或按键顺序",OptKeys);
            row(L"组合键频率",L"按天汇总含 Ctrl、Alt、Win 的组合",OptCombos);
            row(L"鼠标点击热力图",L"按天汇总桌面分区，不保存精确坐标",OptHeat);
            row(L"排除应用",L"跳过其输入、应用时长和 TCP 分类",0,{Ignore},L"编辑 ("+to_wstring(o.excluded.size())+L")");
            row(L"所有统计",L"暂停会立即停止采集并保存当前汇总",0,{Toggle},a.active?L"暂停统计":L"开始统计");
        });
    } else {
        column(0,L"网络选项",Net,4,[&](auto row){
            row(L"计入虚拟网卡",L"包含 VPN 和虚拟交换机，转发流量可能重复",OptVirtual);
            row(L"TCP 连接分类",L"按应用、端口和地区汇总，不保存远端地址",OptTcp);
            row(L"TCP 扩展流量统计",u.adminProcess?L"已获管理员权限，仅计入可测连接":L"需管理员权限，可在常规中设置自启",OptEstats);
            row(L"离线地区库",a.network.regions.size()?L"已补充 "+number(a.network.regions.size())+L" 个 IPv4 地址段":L"内置 IPv4 和 IPv6，可补充 IPv4 地址段",0,{ImportRegions},L"导入 CSV");
        });
        column(1,L"数据保存",Archive,4,[&](auto row){
            row(L"仅保留近三个月的点击热图",L"定期删除更早的鼠标热区，不影响点击总数",OptTrim);
            row(L"本机数据库",L"按 Windows 用户分别保存统计",0,{FolderOpen},L"打开目录");
            row(L"备份全部统计与设置",L"生成独立的 SQLite 数据库副本",0,{Backup},L"创建备份");
            row(L"清除统计数据",L"可分别清除输入、网络或时长",0,{ClearData,-1},L"选择范围");
        });
    }
}
inline void Screen::storage(Box b) {
    auto& p=v.pending;
    button({w-pad-480,21,122,35},L"保存快照",{Snapshot},Save,true);
    float height=std::clamp(b.h*.19f,98.f,118.f);
    metrics({b.x,b.y,b.w,height},{
        {L"未归档按键",number(p[Keys]),L"组合键  "+number(p[Combos])+L" 次",Kbd,blue},
        {L"未归档点击",number(p.clicks()),L"滚轮  "+number(p[Wheel])+L" 格",Mouse,teal},
        {L"未归档流量",bytes(p.traffic()),L"↓ "+bytes(p[Download])+L"    ↑ "+bytes(p[Upload]),Net,violet},
        {L"未归档时长",duration(p.up()),L"活跃  "+duration(p[Active]),Clock,orange}});
    b.y+=height+gap;b.h-=height+gap;
    auto hours=a.options.snapshotHours;
    Str schedule=hours?snapshotLabels[snapshotIndex(hours)]+L"及退出时自动保存":L"自动保存已关闭";
    table(b,L"快照历史",schedule+L"。只归档新增统计，历史总数保持不变。",false);
}
} // namespace lp
