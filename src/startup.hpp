#pragma once
#include "collector.hpp"
#include "app_names.hpp"
#include <shlobj.h>
#include <shellapi.h>
#include <sddl.h>
#include <aclapi.h>
#include <cstdio>
#include <taskschd.h>
#include <wrl/client.h>

namespace lp {
inline Str executable(){
    wchar_t file[32768]{};
    if(!GetModuleFileNameW(nullptr,file,32768))throw std::runtime_error("无法读取程序路径");
    return file;
}
inline constexpr wchar_t loginPath[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline constexpr wchar_t priorName[]=L"LocalPulse";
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
    auto program=executable();
    if(registryText(HKEY_CURRENT_USER,loginPath,productName).empty()&&
       sameFolderUpgrade(program,registryText(HKEY_CURRENT_USER,loginPath,priorName)))
        writeLogin(priorName,program);
}

namespace login {
using Microsoft::WRL::ComPtr;
inline constexpr wchar_t taskName[]=L"Tally - Admin at logon";
inline constexpr wchar_t approvedPath[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\StartupApproved\\Run";
inline constexpr wchar_t layerPath[]=L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers";
enum class Mode {Off,Normal,Admin};
enum class Task {Absent,Disabled,Active,Other,Unknown};
struct State {
    Task task=Task::Absent;
    bool normal=false,blocked=false,occupied=false;
    Str issue;
    bool admin() const {return task==Task::Active;}
    bool enabled() const {return normal||admin();}
    bool adminSelected() const {return admin()&&!normal;}
    Mode change(bool adminSwitch) const {
        if(adminSwitch)return adminSelected()?Mode::Normal:Mode::Admin;
        return enabled()?Mode::Off:Mode::Normal;
    }
    bool matches(Mode m) const {
        return task!=Task::Unknown && normal==(m==Mode::Normal) && admin()==(m==Mode::Admin);
    }
};

inline void check(HRESULT hr) {
    if(FAILED(hr)){
        char code[16]{};
        std::snprintf(code,sizeof(code),"0x%08lX",static_cast<unsigned long>(hr));
        throw std::runtime_error(std::string("无法访问 Windows 任务计划程序（")+code+"）");
    }
}
struct Text {
    BSTR data=nullptr;
    Text()=default;
    explicit Text(const wchar_t* s):data(SysAllocString(s)){if(!data)throw std::bad_alloc();}
    ~Text(){SysFreeString(data);}
    Text(const Text&)=delete;
    Text& operator=(const Text&)=delete;
    operator BSTR()const{return data;}
    Str str()const{return data?Str(data,SysStringLen(data)):Str();}
};
inline Str userSid(){
    HANDLE token=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))throw std::runtime_error("无法识别当前用户");
    alignas(TOKEN_USER) BYTE buf[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]{};
    DWORD used=0;
    auto ok=GetTokenInformation(token,TokenUser,buf,sizeof(buf),&used);
    CloseHandle(token);
    LPWSTR sid=nullptr;
    if(!ok||!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buf)->User.Sid,&sid))
        throw std::runtime_error("无法识别当前用户");
    Str value(sid);LocalFree(sid);
    return value;
}
inline bool elevated(){
    HANDLE token=nullptr;TOKEN_ELEVATION state{};DWORD bytes=0;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return false;
    auto ok=GetTokenInformation(token,TokenElevation,&state,sizeof(state),&bytes);
    CloseHandle(token);
    return ok&&state.TokenIsElevated;
}
inline bool sameUser(const Str& id,const Str& sid){
    if(id.empty())return false;
    if(id==sid)return true;
    // The scheduler may return a SID for the principal and DOMAIN\name for the trigger.
    alignas(SID) BYTE bytes[SECURITY_MAX_SID_SIZE]{};
    wchar_t domain[256]{};
    DWORD len=sizeof(bytes),domainLen=256;SID_NAME_USE type{};
    if(!LookupAccountNameW(nullptr,id.c_str(),bytes,&len,domain,&domainLen,&type))return false;
    PSID expected=nullptr;
    if(!ConvertStringSidToSidW(sid.c_str(),&expected))return false;
    bool match=EqualSid(bytes,expected);LocalFree(expected);return match;
}
inline fs::path installed(){
    PWSTR dir=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_ProgramFiles,0,nullptr,&dir)))
        throw std::runtime_error("找不到 Program Files");
    fs::path base(dir);CoTaskMemFree(dir);
    return base/L"Tally"/L"Tally.exe";
}

// Only manage the specific, single-action logon task for this Windows account.
inline Task classify(ITaskDefinition* definition,const Str& sid,const fs::path& file,bool enabled){
    ComPtr<IPrincipal> principal;check(definition->get_Principal(&principal));
    TASK_RUNLEVEL_TYPE level{};TASK_LOGON_TYPE logon{};
    Text owner;check(principal->get_UserId(&owner.data));
    check(principal->get_RunLevel(&level));check(principal->get_LogonType(&logon));
    if(level!=TASK_RUNLEVEL_HIGHEST||logon!=TASK_LOGON_INTERACTIVE_TOKEN||!sameUser(owner.str(),sid))return Task::Other;
    ComPtr<IActionCollection> actions;check(definition->get_Actions(&actions));
    LONG count=0;check(actions->get_Count(&count));if(count!=1)return Task::Other;
    ComPtr<IAction> action;check(actions->get_Item(1,&action));
    ComPtr<IExecAction> exec;if(FAILED(action.As(&exec)))return Task::Other;
    Text path,args,dir;
    check(exec->get_Path(&path.data));check(exec->get_Arguments(&args.data));check(exec->get_WorkingDirectory(&dir.data));
    if(!sameProgram(trim(path.str()),file)||!args.str().empty()||
       (!dir.str().empty()&&!sameProgram(trim(dir.str()),file.parent_path())))return Task::Other;
    ComPtr<ITriggerCollection> triggers;check(definition->get_Triggers(&triggers));
    check(triggers->get_Count(&count));if(count!=1)return Task::Other;
    ComPtr<ITrigger> trigger;check(triggers->get_Item(1,&trigger));
    ComPtr<ILogonTrigger> onLogin;if(FAILED(trigger.As(&onLogin)))return Task::Other;
    Text user;check(onLogin->get_UserId(&user.data));
    if(!sameUser(user.str(),sid))return Task::Other;
    VARIANT_BOOL active=VARIANT_FALSE;check(trigger->get_Enabled(&active));
    return enabled&&active?Task::Active:Task::Disabled;
}
class Scheduler {
    ComPtr<ITaskService> service;
    ComPtr<ITaskFolder> root;
    Text name{taskName};
    Str sid=userSid();
public:
    Scheduler(){
        check(CoCreateInstance(CLSID_TaskScheduler,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&service)));
        VARIANT empty{};
        check(service->Connect(empty,empty,empty,empty));
        check(service->GetFolder(Text(L"\\"),&root));
    }
    Task inspect(){
        ComPtr<IRegisteredTask> task;
        auto hr=root->GetTask(name,&task);
        if(hr==HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)||hr==HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND))return Task::Absent;
        check(hr);
        ComPtr<ITaskDefinition> definition;check(task->get_Definition(&definition));
        VARIANT_BOOL enabled=VARIANT_FALSE;check(task->get_Enabled(&enabled));
        auto file=installed();
        auto state=classify(definition.Get(),sid,file,enabled!=VARIANT_FALSE);
        if(state==Task::Active&&!fs::is_regular_file(file))state=Task::Disabled;
        return state;
    }
    ComPtr<ITaskDefinition> build(){
        ComPtr<ITaskDefinition> def;check(service->NewTask(0,&def));
        ComPtr<IRegistrationInfo> info;check(def->get_RegistrationInfo(&info));
        check(info->put_Description(Text(L"Tally 登录自启 · 以管理员权限启用 TCP 扩展流量统计")));
        ComPtr<IPrincipal> principal;check(def->get_Principal(&principal));
        Text user(sid.c_str());
        check(principal->put_UserId(user));check(principal->put_LogonType(TASK_LOGON_INTERACTIVE_TOKEN));
        check(principal->put_RunLevel(TASK_RUNLEVEL_HIGHEST));
        ComPtr<ITaskSettings> settings;check(def->get_Settings(&settings));
        check(settings->put_Enabled(VARIANT_TRUE));check(settings->put_StartWhenAvailable(VARIANT_TRUE));
        check(settings->put_DisallowStartIfOnBatteries(VARIANT_FALSE));
        check(settings->put_StopIfGoingOnBatteries(VARIANT_FALSE));
        check(settings->put_ExecutionTimeLimit(Text(L"PT0S")));
        check(settings->put_MultipleInstances(TASK_INSTANCES_IGNORE_NEW));
        ComPtr<ITriggerCollection> triggers;check(def->get_Triggers(&triggers));
        ComPtr<ITrigger> trigger;check(triggers->Create(TASK_TRIGGER_LOGON,&trigger));
        ComPtr<ILogonTrigger> logon;check(trigger.As(&logon));
        check(logon->put_UserId(user));check(logon->put_Delay(Text(L"PT8S")));check(logon->put_Enabled(VARIANT_TRUE));
        ComPtr<IActionCollection> actions;check(def->get_Actions(&actions));
        ComPtr<IAction> action;check(actions->Create(TASK_ACTION_EXEC,&action));
        ComPtr<IExecAction> exec;check(action.As(&exec));
        auto file=installed();
        check(exec->put_Path(Text(file.c_str())));check(exec->put_WorkingDirectory(Text(file.parent_path().c_str())));
        return def;
    }
    void set(bool enable){
        auto old=inspect();
        if(old==Task::Other)throw std::runtime_error("同名任务不属于当前用户的 Tally，未更改");
        if(!enable){
            if(old==Task::Active||old==Task::Disabled)check(root->DeleteTask(name,0));
            return;
        }
        if(old==Task::Active)return;
        auto def=build();
        Text id(sid.c_str());
        VARIANT user{},empty{};user.vt=VT_BSTR;user.bstrVal=id.data;
        ComPtr<IRegisteredTask> registered;
        check(root->RegisterTaskDefinition(name,def.Get(),old==Task::Absent?TASK_CREATE:TASK_UPDATE,
            user,empty,TASK_LOGON_INTERACTIVE_TOKEN,empty,&registered));
        if(inspect()!=Task::Active)throw std::runtime_error("未能确认管理员启动任务，请检查任务计划程序");
    }
};

inline bool approved(const wchar_t* key){
    // Task Manager records disabled Run entries in StartupApproved. Never change its decision.
    BYTE data[32]{};DWORD size=sizeof(data);
    auto result=RegGetValueW(HKEY_CURRENT_USER,approvedPath,key,RRF_RT_REG_BINARY,nullptr,data,&size);
    return result==ERROR_FILE_NOT_FOUND||result==ERROR_PATH_NOT_FOUND||
           (result==ERROR_SUCCESS&&size>0&&(data[0]==2||data[0]==6));
}
inline bool requiresElevation(const Str& path){
    for(auto hive:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE})
        if(lower(registryText(hive,layerPath,path.c_str())).find(L"runasadmin")!=Str::npos)return true;
    return false;
}
inline bool ourRun(const Str& value,const Str& program,const fs::path& target){
    if(value.empty())return false;
    if(sameProgram(value,program)||sameProgram(value,target))return true;
    // A portable login entry may remain when the installed copy is opened.
    // Only recognize local executables with our name and product metadata.
    fs::path file(value);
    if(value.size()<3||value[1]!=L':'||!file.is_absolute()||!sameProgram(L"Tally.exe",file.filename())||
       GetDriveTypeW(file.root_path().c_str())!=DRIVE_FIXED)return false;
    return versionLabels(value).product==productName;
}
inline State read(){
    State state;
    try{
        const auto file=installed();
        auto program=executable();
        for(auto key:{productName,priorName}){
            auto entry=registryText(HKEY_CURRENT_USER,loginPath,key);
            if(entry.empty())continue;
            if(!ourRun(entry,program,file)){
                if(key==productName)state.occupied=true;
                continue;
            }
            if(!approved(key)||requiresElevation(entry)||!fs::is_regular_file(entry))state.blocked=true;
            else state.normal=true;
        }
        state.task=Scheduler().inspect();
    }catch(const std::exception& e){
        state.task=Task::Unknown;state.issue=wide(e.what());
    }
    return state;
}
inline void removeNormal(){
    auto program=executable();auto file=installed();
    for(auto key:{productName,priorName}){
        if(!ourRun(registryText(HKEY_CURRENT_USER,loginPath,key),program,file))continue;
        auto rc=RegDeleteKeyValueW(HKEY_CURRENT_USER,loginPath,key);
        if(rc!=ERROR_SUCCESS&&rc!=ERROR_FILE_NOT_FOUND)throw std::runtime_error("无法移除普通登录启动项");
    }
}
inline bool needsAdmin(const State& s,Mode mode){
    return mode==Mode::Admin||s.admin();
}

// The elevated task always points to a fixed, administrator-owned directory.
// Reject links and writable install locations, even when a copy already exists.
inline void requireProtected(const fs::path& path,bool directory){
    DWORD attr=GetFileAttributesW(path.c_str());
    if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_REPARSE_POINT)||
       bool(attr&FILE_ATTRIBUTE_DIRECTORY)!=directory)throw std::runtime_error("请检查 Program Files 下的 Tally 安装路径");
    PSID owner=nullptr;PACL acl=nullptr;PSECURITY_DESCRIPTOR sd=nullptr;
    if(GetNamedSecurityInfoW(path.c_str(),SE_FILE_OBJECT,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,
                             &owner,nullptr,&acl,nullptr,&sd)!=ERROR_SUCCESS)
        throw std::runtime_error("无法检查 Tally 安装目录权限");
    // Program Files subdirectories inherit an explicit grant for the Windows servicing account.
    alignas(SID) BYTE servicing[SECURITY_MAX_SID_SIZE]{};
    wchar_t domain[256]{};
    DWORD len=sizeof(servicing),domainLen=256;SID_NAME_USE type{};
    bool hasInstaller=LookupAccountNameW(nullptr,L"NT SERVICE\\TrustedInstaller",servicing,&len,domain,&domainLen,&type);
    auto trusted=[&](PSID sid){
        return sid&&(IsWellKnownSid(sid,WinBuiltinAdministratorsSid)||IsWellKnownSid(sid,WinLocalSystemSid)||
                     (hasInstaller&&EqualSid(sid,servicing)));
    };
    bool safe=trusted(owner)&&acl;
    for(DWORD i=0;safe&&i<acl->AceCount;++i){
        LPVOID raw=nullptr;
        if(!GetAce(acl,i,&raw)){safe=false;break;}
        auto ace=static_cast<ACCESS_ALLOWED_ACE*>(raw);
        if(ace->Header.AceFlags&INHERIT_ONLY_ACE)continue;
        if(ace->Header.AceType==ACCESS_DENIED_ACE_TYPE)continue;
        if(ace->Header.AceType!=ACCESS_ALLOWED_ACE_TYPE){safe=false;break;}
        constexpr DWORD change=GENERIC_ALL|GENERIC_WRITE|WRITE_DAC|WRITE_OWNER|DELETE|
                               FILE_WRITE_DATA|FILE_APPEND_DATA|FILE_DELETE_CHILD|FILE_WRITE_ATTRIBUTES;
        if((ace->Mask&change)&&!trusted(&ace->SidStart))safe=false;
    }
    LocalFree(sd);
    if(!safe)throw std::runtime_error("Tally 的安装目录或文件可由普通用户修改，请检查权限");
}
inline void ensureInstalled(){
    auto file=installed(),dir=file.parent_path();
    if(!CreateDirectoryW(dir.c_str(),nullptr)&&GetLastError()!=ERROR_ALREADY_EXISTS)
        throw std::runtime_error("无法在 Program Files 创建 Tally 目录");
    requireProtected(dir,true);
    if(!fs::exists(file)){
        // Create a new file inheriting the protected directory's ACL. Never overwrite an installation.
        std::ifstream in(fs::path(executable()),std::ios::binary);
        if(!in)throw std::runtime_error("无法读取当前程序");
        HANDLE out=CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(out==INVALID_HANDLE_VALUE)throw std::runtime_error("无法安装 Tally.exe");
        char buf[65536];bool ok=true;
        while(in.read(buf,sizeof(buf))||in.gcount()){
            DWORD n=0;
            if(!WriteFile(out,buf,DWORD(in.gcount()),&n,nullptr)||n!=DWORD(in.gcount())){ok=false;break;}
        }
        CloseHandle(out);
        if(!ok||!in.eof()){DeleteFileW(file.c_str());throw std::runtime_error("安装 Tally.exe 失败");}
    }
    requireProtected(file,false);
    if(versionLabels(file.wstring()).product!=productName)
        throw std::runtime_error("安装目录中的程序与 Tally 不符，未更改自启");
}
inline void apply(Mode mode){
    auto before=read();
    if(before.task==Task::Unknown)throw std::runtime_error(utf8(before.issue));
    if(needsAdmin(before,mode)&&!elevated())throw std::runtime_error("更改管理员自启需要管理员权限");
    if(mode==Mode::Admin){
        if(before.task==Task::Other)throw std::runtime_error("同名任务与当前用户或安装路径不符，未更改");
        if(before.occupied)throw std::runtime_error("Tally 启动项指向其他程序，请先核对 Windows 启动应用");
        ensureInstalled();
        Scheduler().set(true); // Establish the replacement before removing the previous entry.
        removeNormal();
    }else if(mode==Mode::Normal){
        auto program=executable();
        if(before.occupied)throw std::runtime_error("另一个程序使用了 Tally 启动项，请先在 Windows 中核对");
        if(requiresElevation(program))throw std::runtime_error("此程序已设置为始终以管理员身份运行，请先在兼容性设置中取消");
        if(!approved(productName))throw std::runtime_error("请先在 Windows 设置的“启动应用”中允许 Tally 启动");
        if(!before.normal&&writeLogin(productName,program)!=ERROR_SUCCESS)throw std::runtime_error("无法写入登录启动项");
        try{
            if(before.admin())Scheduler().set(false);
        }catch(...){
            if(!before.normal&&sameProgram(registryText(HKEY_CURRENT_USER,loginPath,productName),program))
                RegDeleteKeyValueW(HKEY_CURRENT_USER,loginPath,productName);
            throw;
        }
    }else{
        if(before.admin())Scheduler().set(false);
        removeNormal();
    }
    if(!read().matches(mode))throw std::runtime_error("Windows 自启状态未按预期更新，请检查启动应用和任务计划程序");
}

// A short-lived UAC operation runs before the single-instance guard. No caller-provided
// file path, task definition, command or account is accepted.
inline Str request(Mode mode,const Str& sid){
    auto verb=mode==Mode::Admin?L"admin":mode==Mode::Normal?L"normal":L"off";
    return Str(L"--tally-login-")+verb+L"="+sid;
}
inline int helper(const Str& cmd){
    try{
        auto sid=userSid();
        for(auto mode:{Mode::Admin,Mode::Normal,Mode::Off}){
            if(cmd!=request(mode,sid))continue;
            if(!elevated())return ERROR_ELEVATION_REQUIRED;
            apply(mode);return 0;
        }
        throw std::runtime_error("需要当前 Windows 用户的管理员授权");
    }catch(const std::exception& e){
        MessageBoxW(nullptr,wide(e.what()).c_str(),L"Tally · 登录启动",MB_OK|MB_ICONWARNING);
        return ERROR_GEN_FAILURE;
    }
}
inline HANDLE elevate(HWND window,Mode mode){
    auto path=executable(),args=request(mode,userSid());
    SHELLEXECUTEINFOW op{};op.cbSize=sizeof(op);op.hwnd=window;
    op.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC;
    op.lpVerb=L"runas";op.lpFile=path.c_str();op.lpParameters=args.c_str();op.nShow=SW_SHOWNORMAL;
    if(!ShellExecuteExW(&op)){
        if(GetLastError()==ERROR_CANCELLED)return nullptr;
        throw std::runtime_error("无法请求管理员权限");
    }
    return op.hProcess;
}
} // namespace login
} // namespace lp
