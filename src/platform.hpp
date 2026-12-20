#pragma once
#include "export.hpp"
#include "resources.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windowsx.h>
#include <wtsapi32.h>

namespace lp {
constexpr UINT trayEvent=WM_APP+27;
// Stable private identifier used by both versions to activate an existing window.
constexpr wchar_t className[]=L"LocalPulse.Desktop.v1";
inline HINSTANCE module(){return GetModuleHandleW(nullptr);}
inline Str executable(){
    wchar_t file[32768]{};
    GetModuleFileNameW(nullptr,file,32768);
    return file;
}
inline fs::path dataFolder(const fs::path& root) {
    auto current=root/productName,prior=root/L"LocalPulse";
    if(!fs::exists(current/L"stats.sqlite")&&fs::is_regular_file(prior/L"stats.sqlite"))return prior;
    return current;
}
inline fs::path localFolder() {
    PWSTR path=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&path)))
        throw std::runtime_error("LocalAppData unavailable");
    fs::path root(path);CoTaskMemFree(path);
    root=dataFolder(root);fs::create_directories(root);
    return root;
}
constexpr wchar_t loginPath[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t priorName[]=L"LocalPulse";
inline bool sameProgram(const Str& command,const fs::path& program){
    return _wcsicmp(command.c_str(),program.c_str())==0;
}
inline bool sameFolderUpgrade(const fs::path& program,const Str& previous){
    return sameProgram(L"Tally.exe",program.filename())&&sameProgram(previous,program.parent_path()/L"LocalPulse.exe");
}
inline LSTATUS writeLogin(const wchar_t* name,const Str& program){
    auto cmd=L"\""+program+L"\"";
    return RegSetKeyValueW(HKEY_CURRENT_USER,loginPath,name,REG_SZ,cmd.c_str(),DWORD((cmd.size()+1)*sizeof(wchar_t)));
}
inline void upgradeLogin(){
    // Keep an existing same-folder entry in its original slot so Windows
    // retains the user's startup preference, including a disabled entry.
    auto program=executable();
    if(registryText(HKEY_CURRENT_USER,loginPath,productName).empty()&&
       sameFolderUpgrade(program,registryText(HKEY_CURRENT_USER,loginPath,priorName)))
        writeLogin(priorName,program);
}
inline bool registeredStartup() {
    auto program=executable();
    return sameProgram(registryText(HKEY_CURRENT_USER,loginPath,productName),program)||
           sameProgram(registryText(HKEY_CURRENT_USER,loginPath,priorName),program);
}
inline void startup(bool enabled) {
    auto program=executable();
    if(enabled){
        auto target=registryText(HKEY_CURRENT_USER,loginPath,productName);
        if(!target.empty()&&!sameProgram(target,program))throw std::runtime_error("Tally startup entry already in use");
        auto rc=writeLogin(productName,program);
        if(rc!=ERROR_SUCCESS)throw std::runtime_error("Cannot change login setting: "+std::to_string(rc));
    }else{
        for(auto name:{productName,priorName}){
            if(!sameProgram(registryText(HKEY_CURRENT_USER,loginPath,name),program))continue;
            auto rc=RegDeleteKeyValueW(HKEY_CURRENT_USER,loginPath,name);
            if(rc!=ERROR_SUCCESS&&rc!=ERROR_FILE_NOT_FOUND)throw std::runtime_error("Cannot change login setting: "+std::to_string(rc));
        }
    }
}
inline bool confirm(HWND parent,Str title,Str msg) {
    return MessageBoxW(parent,msg.c_str(),title.c_str(),MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
}
inline void error(HWND parent,Str msg) {
    MessageBoxW(parent,msg.c_str(),productName,MB_ICONWARNING|MB_OK);
}
inline Str fileDialog(HWND h,bool save,const Str& initial,const wchar_t* ext,const wchar_t* filter) {
    vector<wchar_t> buf(32768);
    std::copy(initial.begin(),initial.end(),buf.begin());
    OPENFILENAMEW dialog{};
    dialog.lStructSize=sizeof(dialog);dialog.hwndOwner=h;
    dialog.lpstrFilter=filter;dialog.lpstrFile=buf.data();dialog.nMaxFile=DWORD(buf.size());dialog.lpstrDefExt=ext;
    dialog.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save?GetSaveFileNameW(&dialog):GetOpenFileNameW(&dialog))return buf.data();
    if(CommDlgExtendedError())throw std::runtime_error("File dialog unavailable");
    return {};
}
struct InputDialog {Str title,hint,value;};
inline INT_PTR CALLBACK textProc(HWND h,UINT msg,WPARAM w,LPARAM l) {
    if(msg==WM_INITDIALOG){
        SetWindowLongPtrW(h,DWLP_USER,l);
        auto p=reinterpret_cast<InputDialog*>(l);
        SetWindowTextW(h,p->title.c_str());
        SetDlgItemTextW(h,IDC_HINT,p->hint.c_str());
        SetDlgItemTextW(h,IDC_VALUE,p->value.c_str());
        SendDlgItemMessageW(h,IDC_VALUE,EM_SETLIMITTEXT,4096,0);
        SendDlgItemMessageW(h,IDC_VALUE,EM_SETSEL,0,-1);
        return TRUE;
    }
    if(msg==WM_COMMAND&&(LOWORD(w)==IDOK||LOWORD(w)==IDCANCEL)) {
        auto p=reinterpret_cast<InputDialog*>(GetWindowLongPtrW(h,DWLP_USER));
        wchar_t text[4097]{};
        if(LOWORD(w)==IDOK){GetDlgItemTextW(h,IDC_VALUE,text,4097);p->value=trim(text);}
        EndDialog(h,LOWORD(w));return TRUE;
    }
    return FALSE;
}
inline std::optional<Str> prompt(HWND parent,const Str& title,const Str& hint,const Str& initial) {
    InputDialog data{title,hint,initial};
    if(DialogBoxParamW(module(),MAKEINTRESOURCEW(IDD_EDIT),parent,textProc,reinterpret_cast<LPARAM>(&data))!=IDOK)return {};
    return data.value;
}
class TrayIcon {
    NOTIFYICONDATAW data{};
public:
    bool shown=false;
    void set(HWND h,bool active,bool force=false) {
        data.cbSize=sizeof(data);data.hWnd=h;data.uID=1;
        data.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;data.uCallbackMessage=trayEvent;
        data.hIcon=LoadIconW(module(),MAKEINTRESOURCEW(IDI_APP));
        lstrcpynW(data.szTip,active?L"Tally · 统计中\n右键暂停或退出":L"Tally · 已暂停\n单击打开窗口",128);
        if(force)shown=false;
        bool ok=Shell_NotifyIconW(shown?NIM_MODIFY:NIM_ADD,&data);
        if(!ok&&shown)ok=Shell_NotifyIconW(NIM_ADD,&data);
        shown=ok;
    }
    void hint(bool active){
        data.uFlags=NIF_INFO;
        data.dwInfoFlags=NIIF_INFO;
        lstrcpynW(data.szInfoTitle,L"Tally 已缩至托盘",64);
        lstrcpynW(data.szInfo,active?L"本地统计仍在运行。右键图标可暂停或退出。":L"统计已暂停。单击图标重新打开，右键退出。",256);
        Shell_NotifyIconW(NIM_MODIFY,&data);
    }
    void remove(){if(shown)Shell_NotifyIconW(NIM_DELETE,&data);shown=false;}
    ~TrayIcon(){remove();}
};

class WindowSurface {
    ComPtr<ID2D1HwndRenderTarget> target;
public:
    float scale=1;
    void layout(HWND h,UI& ui){
        RECT r{};GetClientRect(h,&r);
        if(r.right<=0||r.bottom<=0)return;
        scale=std::min({GetDpiForWindow(h)/96.f,r.right/980.f,r.bottom/670.f});
        ui.w=r.right/scale;ui.h=r.bottom/scale;
        if(target) {
            if(FAILED(target->Resize({UINT32(r.right),UINT32(r.bottom)}))){ui.releaseGraphics();target.Reset();}
            else target->SetDpi(96*scale,96*scale);
        }
    }
    void paint(HWND h,Graphics& g,UI& ui){
        if(IsIconic(h))return;
        if(!target) {
            layout(h,ui);
            RECT r{};GetClientRect(h,&r);
            auto win=D2D1::HwndRenderTargetProperties(h,{UINT32(r.right),UINT32(r.bottom)});
            auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(),96*scale,96*scale);
            auto rc=g.factory->CreateHwndRenderTarget(properties,win,&target);
            if(FAILED(rc)){
                properties.type=D2D1_RENDER_TARGET_TYPE_SOFTWARE;
                graphicsCheck(g.factory->CreateHwndRenderTarget(properties,win,&target));
            }
        }
        target->BeginDraw();
        ui.draw(g,target.Get());
        auto result=target->EndDraw();
        if(result==D2DERR_RECREATE_TARGET){ui.releaseGraphics();target.Reset();InvalidateRect(h,nullptr,FALSE);}
        else graphicsCheck(result);
    }
};
} // namespace lp
