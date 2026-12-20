#pragma once
#include "draw.hpp"
#include "app_names.hpp"
#include <appmodel.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlguid.h>

namespace lp {
inline bool iconName(const Str& s){
    return s.size()>4&&s.size()<=255&&s.ends_with(L".exe")&&
        s.find_first_of(L"\\/:*?\"<>|")==Str::npos&&s.find(L'\0')==Str::npos;
}

struct AppDetails {Str title;vector<BYTE> pixels;};
// This object lives on one COM worker. No Shell or file operations during paint.
class WindowsIconSource {
    ComPtr<IWICImagingFactory> wic;
    struct Link {Str file,label;bool direct=false;};
    map<Str,Str> packages;
    map<Str,Link> shortcuts;
    vector<BYTE> blankDocument;
    ULONGLONG indexed=0;
    // Some sessions return an NT device path even for QueryFullProcessImageName.
    // Resolve only local volume names that Windows maps to a drive letter.
    static Str drivePath(const Str& path){
        if(path.starts_with(L"\\\\?\\")||path.starts_with(L"\\??\\"))return path.substr(4);
        if(!path.starts_with(L"\\Device\\HarddiskVolume"))return path;
        auto end=path.find(L'\\',8);
        if(end==Str::npos)return {};
        DWORD drives=GetLogicalDrives();
        for(int i=0;i<26;++i)if(drives&(1u<<i)){
            wchar_t letter[]={wchar_t(L'A'+i),L':',0},device[1024]{};
            if(QueryDosDeviceW(letter,device,1024)&&wcslen(device)==end&&_wcsnicmp(device,path.c_str(),end)==0)
                return letter+path.substr(end);
        }
        return {};
    }
    static bool localExe(const Str& file){
        if(file.size()<7||file[1]!=L':'||file[2]!=L'\\'||file.find(L':',2)!=Str::npos||
           !iconName(lower(fs::path(file).filename().wstring())))return false;
        auto drive=GetDriveTypeW(file.substr(0,3).c_str());
        if(drive!=DRIVE_FIXED&&drive!=DRIVE_REMOVABLE&&drive!=DRIVE_RAMDISK)return false;
        auto flags=GetFileAttributesW(file.c_str());
        return flags!=INVALID_FILE_ATTRIBUTES&&!(flags&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS));
    }
    vector<BYTE> raster(IWICBitmapSource* src)const{
        UINT w=0,h=0;
        if(!src||FAILED(src->GetSize(&w,&h))||!w||!h||w>1024||h>1024)return {};
        ComPtr<IWICFormatConverter> color;
        if(FAILED(wic->CreateFormatConverter(&color))||FAILED(color->Initialize(src,GUID_WICPixelFormat32bppPBGRA,
            WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return {};
        UINT side=std::max(w,h);
        UINT x=std::max(1u,w*iconSide/side),y=std::max(1u,h*iconSide/side);
        ComPtr<IWICBitmapScaler> scale;
        if(FAILED(wic->CreateBitmapScaler(&scale))||FAILED(scale->Initialize(color.Get(),x,y,
            side>iconSide?WICBitmapInterpolationModeFant:WICBitmapInterpolationModeCubic)))return {};
        vector<BYTE> bytes(iconBytes);
        UINT offset=((iconSide-y)/2*iconSide+(iconSide-x)/2)*4;
        if(FAILED(scale->CopyPixels(nullptr,iconSide*4,iconBytes-offset,bytes.data()+offset)))return {};
        for(int i=3;i<iconBytes;i+=4)if(bytes[i]>20)return bytes;
        return {};
    }
    vector<BYTE> fromIcon(HICON icon)const{
        if(!icon)return {};
        ComPtr<IWICBitmap> bmp;
        auto hr=wic->CreateBitmapFromHICON(icon,&bmp);
        DestroyIcon(icon);
        return SUCCEEDED(hr)?raster(bmp.Get()):vector<BYTE>{};
    }
    bool placeholder(const vector<BYTE>& pixels){
        if(pixels.empty())return true;
        if(blankDocument.empty()){
            SHSTOCKICONINFO stock{};stock.cbSize=sizeof(stock);
            if(FAILED(SHGetStockIconInfo(SIID_DOCNOASSOC,SHGSI_ICONLOCATION,&stock)))return false;
            HICON h=nullptr;
            SHDefExtractIconW(stock.szPath,stock.iIcon,0,&h,nullptr,256);
            blankDocument=fromIcon(h);
            if(blankDocument.empty())return false;
        }
        // AppsFolder sometimes succeeds but supplies the blank document. Its
        // resampling differs slightly from the stock icon on high-DPI screens.
        int delta=0;
        for(int i=0;i<iconBytes;++i){
            delta+=std::abs(int(pixels[i])-blankDocument[i]);
            if(delta>3*iconBytes)return false;
        }
        return true;
    }
    static Str display(IShellItem* item,SIGDN type){
        PWSTR p=nullptr;
        if(FAILED(item->GetDisplayName(type,&p))||!p)return {};
        Str s(p);CoTaskMemFree(p);return s;
    }
    vector<BYTE> packageIcon(const Str& id,Str& title){
        // A packaged process can have an empty or unrelated launcher EXE icon.
        if(id.empty()||id.size()>256||id.find(L'!')==Str::npos||id.find_first_of(L"\\/:")!=Str::npos)return {};
        auto uri=L"shell:AppsFolder\\"+id;
        ComPtr<IShellItem> app;
        if(FAILED(SHCreateItemFromParsingName(uri.c_str(),nullptr,IID_PPV_ARGS(&app))))return {};
        auto name=cleanTitle(display(app.Get(),SIGDN_NORMALDISPLAY));
        if(lower(name)!=lower(id))title=name;
        ComPtr<IShellItemImageFactory> item;
        if(!wic||FAILED(app.As(&item)))return {};
        HBITMAP image=nullptr;
        auto flags=SIIGBF(SIIGBF_ICONONLY|SIIGBF_BIGGERSIZEOK);
        if(FAILED(item->GetImage({iconSide,iconSide},flags,&image))||!image)return {};
        ComPtr<IWICBitmap> bmp;
        auto hr=wic->CreateBitmapFromHBITMAP(image,nullptr,WICBitmapUsePremultipliedAlpha,&bmp);
        DeleteObject(image);
        if(FAILED(hr))return {};
        auto pixels=raster(bmp.Get());
        if(placeholder(pixels))return {};
        return pixels;
    }
    vector<BYTE> fileIcon(const Str& path,Str& title){
        if(!localExe(path))return {};
        if(title.empty()){
            auto key=lower(fs::path(path).filename().wstring());
            indexApplications();
            auto link=shortcuts.find(key);
            Str label;
            if(link!=shortcuts.end()&&lower(link->second.file)==lower(path))label=link->second.label;
            title=desktopTitle(key,label,versionLabels(path));
        }
        if(!wic)return {};
        HICON h=nullptr;
        SHDefExtractIconW(path.c_str(),0,0,&h,nullptr,iconSide);
        auto data=fromIcon(h);
        if(!data.empty())return data;
        SHFILEINFOW info{};
        if(SHGetFileInfoW(path.c_str(),0,&info,sizeof(info),SHGFI_ICON|SHGFI_LARGEICON))
            return fromIcon(info.hIcon);
        return {};
    }
    static Str labelKey(Str name){
        name=lower(name);
        std::erase_if(name,[](wchar_t ch){return ch==L' '||ch==L'-'||ch==L'_';});
        return name;
    }
    // Only needed for old rows without a recorded icon. Discard the temporary
    // index with this worker and never copy shortcut targets into the database.
    void indexApplications(){
        auto now=GetTickCount64();
        if(indexed&&now-indexed<300000)return;
        indexed=now;packages.clear();shortcuts.clear();
        ComPtr<IShellItem> apps;
        ComPtr<IEnumShellItems> it;
        if(FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder,KF_FLAG_DEFAULT,nullptr,IID_PPV_ARGS(&apps)))||
           FAILED(apps->BindToHandler(nullptr,BHID_EnumItems,IID_PPV_ARGS(&it))))return;
        // System.Link.TargetParsingPath
        constexpr PROPERTYKEY targetPath={{0xb9b4b3fc,0x2b51,0x4a42,{0xb5,0xd8,0x32,0x41,0x46,0xaf,0xcf,0x25}},2};
        constexpr PROPERTYKEY arguments={{0x436f2667,0x14e2,0x4feb,{0xb3,0x0a,0x14,0x6c,0x53,0xb5,0xb6,0x74}},100};
        for(int i=0;i<4096;++i){
            ComPtr<IShellItem> item;
            ULONG fetched=0;
            if(it->Next(1,&item,&fetched)!=S_OK||!fetched)break;
            auto id=display(item.Get(),SIGDN_PARENTRELATIVEPARSING);
            if(id.find(L'!')!=Str::npos&&id.find_first_of(L"\\/:")==Str::npos){
                auto label=labelKey(display(item.Get(),SIGDN_NORMALDISPLAY));
                if(!label.empty())packages.try_emplace(label,id);
                auto family=id.substr(0,id.find(L'_'));
                auto dot=family.find_last_of(L'.');
                if(dot!=Str::npos&&dot+1<family.size())packages.try_emplace(labelKey(family.substr(dot+1)),id);
            }else{
                ComPtr<IShellItem2> info;
                PWSTR p=nullptr;
                if(SUCCEEDED(item.As(&info))&&SUCCEEDED(info->GetString(targetPath,&p))&&p){
                    Str target(p);CoTaskMemFree(p);
                    auto key=lower(fs::path(target).filename().wstring());
                    if(iconName(key)){
                        auto label=cleanTitle(display(item.Get(),SIGDN_NORMALDISPLAY));
                        if(label.starts_with(L"卸载")||lower(label).starts_with(L"uninstall"))continue;
                        // A shortcut to a folder/document labels that document,
                        // not the executable it invokes (notably explorer.exe).
                        PWSTR args=nullptr;
                        bool direct=FAILED(info->GetString(arguments,&args))||!args||!*args;
                        CoTaskMemFree(args);
                        auto& link=shortcuts[key];
                        if(link.file.empty()||(direct&&!link.direct))link={target,direct?label:Str{},direct};
                        else if(direct&&link.direct&&label!=link.label)link.label.clear();
                    }
                }
            }
        }
    }
    vector<BYTE> history(const Str& key,Str& title){
        wchar_t dir[MAX_PATH]{};
        for(auto get:{GetSystemDirectoryW,GetWindowsDirectoryW}){
            auto n=get(dir,MAX_PATH);
            if(n&&n<MAX_PATH){
                auto data=fileIcon((fs::path(dir)/key).wstring(),title);
                if(!data.empty())return data;
            }
        }
        auto reg=L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\"+key;
        for(auto root:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE})
            for(DWORD flag:{RRF_SUBKEY_WOW6464KEY,RRF_SUBKEY_WOW6432KEY}){
                wchar_t target[4096]{};DWORD size=sizeof(target);
                if(RegGetValueW(root,reg.c_str(),nullptr,RRF_RT_REG_SZ|RRF_RT_REG_EXPAND_SZ|flag,
                     nullptr,target,&size)==ERROR_SUCCESS){
                    auto data=fileIcon(trim(target),title);
                    if(!data.empty())return data;
                }
            }
        // Search only explicit, local PATH entries. Never use the working directory.
        DWORD n=GetEnvironmentVariableW(L"PATH",nullptr,0);
        if(n>0&&n<=32768){
            vector<wchar_t> env(n);
            if(GetEnvironmentVariableW(L"PATH",env.data(),n)<n){
                std::wistringstream in(env.data());
                Str part;
                while(std::getline(in,part,L';')){
                    auto data=fileIcon((fs::path(trim(part))/key).wstring(),title);
                    if(!data.empty())return data;
                }
            }
        }
        indexApplications();
        if(auto it=shortcuts.find(key);it!=shortcuts.end()){
            auto data=fileIcon(it->second.file,title);
            if(!data.empty())return data;
        }
        auto id=packages.find(labelKey(key.substr(0,key.size()-4)));
        return id!=packages.end()?packageIcon(id->second,title):vector<BYTE>{};
    }
public:
    bool hasIndex()const{return indexed!=0;}
    void releaseIndex(){indexed=0;packages.clear();shortcuts.clear();}
    WindowsIconSource(){
        CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic));
    }
    AppDetails read(const Str& key,const Str& path={},const Str& aumid={}){
        if(!iconName(key))return {};
        AppDetails result;
        if(!aumid.empty()){
            result.pixels=packageIcon(aumid,result.title);
            if(!result.pixels.empty())return result;
        }
        if(!path.empty()){
            auto file=drivePath(path);
            if(!file.empty()){
                result.pixels=fileIcon(file,result.title);
                return result;
            }
            // An unmapped local volume may still have a registered app entry.
        }
        result.pixels=history(key,result.title);
        return result;
    }
};
} // namespace lp
