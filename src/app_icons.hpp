#pragma once
#include "icon_source.hpp"
#include "store.hpp"
#include <condition_variable>
#include <mutex>
#include <thread>

namespace lp {
constexpr UINT iconsReady=WM_APP+29;

// The worker sends only owned metadata and a ticket. Entry state, SQLite and all
// Direct2D objects stay on the UI thread, even when the app is in the tray.
class AppIcons {
    struct Job {Str key,path,id;uint64_t ticket;};
    struct Result {Str key;uint64_t ticket;AppDetails details;};
    struct Entry {
        Str name,title;
        vector<BYTE> data;
        ComPtr<ID2D1Bitmap> texture;
        uint64_t ticket=0,used=0,retry=0,lastLookup=0;
        size_t file=0;
        bool dirty=false,renamed=false;
        int tone=0;
        void assign(vector<BYTE> pixels){
            data=std::move(pixels);
            texture.Reset();
            // Only back transparent glyphs that would disappear into the page.
            // Test premultiplied luminance without changing the source pixels.
            int opaque=0,pale=0,deep=0;
            for(int i=0;i<iconBytes;i+=4){
                int a=data[i+3];
                if(a<96)continue;
                int luma=(54*data[i+2]+183*data[i+1]+19*data[i])/256;
                ++opaque;
                pale+=luma*10>a*8;
                deep+=luma*10<a*3;
            }
            tone=0;
            if(opaque<iconSide*iconSide*.82)
                tone=deep*10>opaque*9?-1:pale*10>opaque*9?1:0;
        }
    };
    std::mutex lock;
    std::condition_variable wake;
    std::deque<Job> queue;
    std::deque<Result> ready;
    std::thread worker;
    bool stopping=false;
    map<Str,Entry> entries;
    ComPtr<ID2D1RenderTarget> surface;
    uint64_t sequence=0,namesVersion=0;
    void process(HWND owner){
        auto com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
        {
            WindowsIconSource source;
            for(;;){
                Job job;
                {
                    std::unique_lock guard(lock);
                    auto work=[&]{return stopping||!queue.empty();};
                    if(source.hasIndex()){
                        if(!wake.wait_for(guard,cal::seconds(90),work)){
                            guard.unlock();source.releaseIndex();continue;
                        }
                    }else wake.wait(guard,work);
                    if(stopping)break;
                    job=std::move(queue.front());queue.pop_front();
                }
                AppDetails data;
                try{data=source.read(job.key,job.path,job.id);}
                catch(const std::exception&){/* A single damaged icon should not interrupt statistics. */}
                std::lock_guard guard(lock);
                if(stopping)break;
                ready.push_back({std::move(job.key),job.ticket,std::move(data)});
                if(owner&&ready.size()==1)PostMessageW(owner,iconsReady,0,0);
            }
        }
        if(SUCCEEDED(com))CoUninitialize();
    }
    Entry& entry(const Str& key,const Str& name){
        if(auto it=entries.find(key);it!=entries.end()){
            it->second.used=++sequence;
            return it->second;
        }
        if(entries.size()>=iconLimit){
            auto oldest=std::min_element(entries.begin(),entries.end(),[](const auto& a,const auto& b){
                return a.second.used<b.second.used;
            });
            entries.erase(oldest);
        }
        auto& e=entries[key];e.name=name;e.used=++sequence;
        return e;
    }
    void request(Entry& e,const Str& key,const Str& path={},HANDLE process=nullptr){
        if(!worker.joinable())return;
        auto now=GetTickCount64();
        size_t file=path.empty()?0:(std::hash<Str>{}(path)|size_t(1));
        if(!file&&((!e.data.empty()&&!e.title.empty())||e.ticket||now<e.retry))return;
        // The statistics combine executables with identical names. Avoid
        // thrashing when two installations are running at the same time.
        if(file&&e.file&&(e.ticket||now-e.lastLookup<30000||(now<e.retry&&file==e.file)))return;
        // Use the open process handle while it is valid. No PID or handle is
        // retained, and the worker does not have to reopen a short-lived app.
        Str id;
        if(process){
            wchar_t buf[256]{};UINT32 n=256;
            if(GetApplicationUserModelId(process,&n,buf)==ERROR_SUCCESS)id=buf;
        }
        std::lock_guard guard(lock);
        if(stopping||queue.size()>=128)return;
        e.ticket=++sequence;e.file=file;e.lastLookup=now;
        Job job{key,path,std::move(id),e.ticket};
        if(file)queue.push_front(std::move(job));else queue.push_back(std::move(job));
        wake.notify_one();
    }
public:
    ~AppIcons(){
        {
            std::lock_guard guard(lock);
            stopping=true;wake.notify_one();
        }
        if(worker.joinable())worker.join();
    }
    void start(HWND owner){
        if(worker.joinable())return;
        try{worker=std::thread([this,owner]{process(owner);});}
        catch(const std::system_error&){/* Cached images and monograms remain usable. */}
    }
    void releaseGraphics(){
        if(!surface)return;
        for(auto& [_,e]:entries)e.texture.Reset();
        surface.Reset();
    }
    void restore(Store& db){
        // Discard old work when statistics are cleared. In-flight results cannot
        // match any new ticket, even for an executable with the very same name.
        {
            std::lock_guard guard(lock);
            queue.clear();ready.clear();
        }
        entries.clear();surface.Reset();++namesVersion;
        for(auto& [name,data]:db.loadIcons()){
            auto key=lower(name);
            if(iconName(key))entry(key,name).assign(std::move(data));
        }
        for(auto& [name,title]:db.loadAppNames()){
            auto key=lower(name);
            if(iconName(key))entry(key,name).title=cleanTitle(title);
        }
    }
    uint64_t titleVersion()const{return namesVersion;}
    Str displayName(const Str& name)const{
        auto it=entries.find(lower(name));
        if(it!=entries.end()&&!it->second.title.empty())return it->second.title;
        return titleOrStem(name);
    }
    void observe(const Str& name,const Str& path,HANDLE process){
        auto key=lower(name);
        if(iconName(key))request(entry(key,name),key,path,process);
    }
    bool receive(){
        std::deque<Result> results;
        {
            std::lock_guard guard(lock);
            ready.swap(results);
        }
        bool changed=false;
        for(auto& result:results){
            auto it=entries.find(result.key);
            if(it==entries.end()||it->second.ticket!=result.ticket)continue;
            auto& e=it->second;
            e.ticket=0;
            auto& [title,pixels]=result.details;
            e.retry=GetTickCount64()+(pixels.empty()?300000:21600000);
            if(!title.empty()&&title!=e.title){
                e.title=std::move(title);++namesVersion;e.renamed=changed=true;
            }
            if(pixels.size()!=iconBytes||pixels==e.data)continue;
            e.assign(std::move(pixels));e.dirty=changed=true;
        }
        return changed;
    }
    void save(Store& db){
        receive();
        AppImages updates;
        map<Str,Str> titles;
        for(auto& [_,e]:entries){
            if(e.dirty)updates.emplace(e.name,e.data);
            if(e.renamed)titles.emplace(e.name,e.title);
        }
        db.saveIcons(updates,titles);
        for(auto& [_,e]:entries)e.dirty=e.renamed=false;
    }
    // A history-only name may have no path. Only resolve it on first display.
    void lookup(const Str& name,const Options& opts){
        if(!opts.app||!opts.consent||!opts.enabled)return;
        auto key=lower(name);
        if(iconName(key)&&!opts.excluded.contains(key))request(entry(key,name),key);
    }
    // Resolve off-page rows too, so a name search works before visiting every
    // page. Do not evict a visible item just to prefetch an old record.
    void prime(const map<Str,Stats>& apps,const Options& opts){
        if(!opts.app||!opts.consent||!opts.enabled||!worker.joinable())return;
        for(auto& [name,_]:apps){
            auto it=entries.find(lower(name));
            if(it==entries.end()?entries.size()<iconLimit:it->second.title.empty())lookup(name,opts);
        }
    }
    bool pending()const{
        return std::any_of(entries.begin(),entries.end(),[](auto& it){return it.second.ticket!=0;});
    }
    bool draw(Canvas& c,Box box,const Str& name,const Options& opts,bool exporting){
        auto key=lower(name);
        if(!iconName(key))return false;
        auto it=entries.find(key);
        if(it==entries.end()||it->second.data.empty()){
            if(!exporting)lookup(name,opts);
            return false;
        }
        auto& e=it->second;
        if(e.title.empty()&&!exporting)lookup(name,opts);
        e.used=++sequence;
        // A PNG render target cannot use the window's device-dependent bitmap.
        ComPtr<ID2D1Bitmap> temporary;
        if(!exporting&&surface.Get()!=c.rt){releaseGraphics();surface=c.rt;}
        auto& bitmap=exporting?temporary:e.texture;
        if(!bitmap){
            auto props=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
            if(FAILED(c.rt->CreateBitmap(D2D1::SizeU(iconSide,iconSide),e.data.data(),iconSide*4,props,&bitmap)))return false;
        }
        if(e.tone==(dark?-1:1)){
            c.fill(box,dark?0xf5f5f7u:0x303035u,box.w*.24f);
            box=box.pad(box.w*.095f);
        }
        float dx=96,dy=96;c.rt->GetDpi(&dx,&dy);
        auto snap=[](float v,float dpi){return std::round(v*dpi/96.f)*96.f/dpi;};
        auto dst=D2D1::RectF(snap(box.x,dx),snap(box.y,dy),snap(box.right(),dx),snap(box.bottom(),dy));
        c.rt->DrawBitmap(bitmap.Get(),dst,1.f,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        return true;
    }
};
} // namespace lp
