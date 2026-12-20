#pragma once
#include "model.hpp"

// Small subset of the Windows inbox SQLite ABI. Import from winsqlite3.dll.
extern "C" {
struct sqlite3;
struct sqlite3_stmt;
struct sqlite3_backup;
int sqlite3_open16(const void*,sqlite3**);
int sqlite3_close_v2(sqlite3*);
int sqlite3_busy_timeout(sqlite3*,int);
int sqlite3_exec(sqlite3*,const char*,int(*)(void*,int,char**,char**),void*,char**);
const void* sqlite3_errmsg16(sqlite3*);
int sqlite3_prepare_v2(sqlite3*,const char*,int,sqlite3_stmt**,const char**);
int sqlite3_finalize(sqlite3_stmt*);
int sqlite3_step(sqlite3_stmt*);
int sqlite3_reset(sqlite3_stmt*);
int sqlite3_bind_int64(sqlite3_stmt*,int,long long);
int sqlite3_bind_text16(sqlite3_stmt*,int,const void*,int,void(*)(void*));
int sqlite3_bind_blob(sqlite3_stmt*,int,const void*,int,void(*)(void*));
const void* sqlite3_column_blob(sqlite3_stmt*,int);
int sqlite3_column_bytes(sqlite3_stmt*,int);
long long sqlite3_column_int64(sqlite3_stmt*,int);
const void* sqlite3_column_text16(sqlite3_stmt*,int);
sqlite3_backup* sqlite3_backup_init(sqlite3*,const char*,sqlite3*,const char*);
int sqlite3_backup_step(sqlite3_backup*,int);
int sqlite3_backup_finish(sqlite3_backup*);
}

namespace lp {
inline void checkSql(sqlite3* db,int rc) {
    if(rc!=0) throw std::runtime_error("SQLite: "+utf8(static_cast<const wchar_t*>(sqlite3_errmsg16(db))));
}
class Query {
    sqlite3* db;
    sqlite3_stmt* stmt=nullptr;
public:
    Query(sqlite3* d,const char* sql):db(d){checkSql(db,sqlite3_prepare_v2(db,sql,-1,&stmt,nullptr));}
    Query(const Query&)=delete;
    ~Query(){sqlite3_finalize(stmt);}
    void bind(int i,i64 v){checkSql(db,sqlite3_bind_int64(stmt,i,v));}
    void bind(int i,const Str& s) {
        auto transient=reinterpret_cast<void(*)(void*)>(-1);
        checkSql(db,sqlite3_bind_text16(stmt,i,s.c_str(),int(s.size()*sizeof(wchar_t)),transient));
    }
    void pixels(int i,const vector<BYTE>& v) {
        checkSql(db,sqlite3_bind_blob(stmt,i,v.data(),int(v.size()),reinterpret_cast<void(*)(void*)>(-1)));
    }
    vector<BYTE> pixels(int i)const {
        auto p=static_cast<const BYTE*>(sqlite3_column_blob(stmt,i));
        if(!p||sqlite3_column_bytes(stmt,i)!=iconBytes)return {};
        return {p,p+iconBytes};
    }
    bool row() {
        int r=sqlite3_step(stmt);
        if(r==100)return true;
        if(r==101)return false;
        checkSql(db,r);
        return false;
    }
    void run(){while(row()){} checkSql(db,sqlite3_reset(stmt));}
    i64 num(int i=0)const{return sqlite3_column_int64(stmt,i);}
    Str str(int i=0)const{
        auto p=static_cast<const wchar_t*>(sqlite3_column_text16(stmt,i));
        return p?p:L"";
    }
};
class Store {
    sqlite3* db=nullptr;
    uint64_t version=0;
    Stats archived;
    bool archiveLoaded=false;
    Stats archivedTotals() {
        Stats result;
        Query q(db,"SELECT f,sum(n) FROM increments GROUP BY f");
        while(q.row())result[int(q.num())]=q.num(1);
        return result;
    }
    void sql(const char* s){checkSql(db,sqlite3_exec(db,s,nullptr,nullptr,nullptr));}
    template<class F> void transaction(F f,bool statsChanged=true) {
        sql("BEGIN IMMEDIATE");
        try { f(); sql("COMMIT");if(statsChanged)++version; }
        catch(...) {sqlite3_exec(db,"ROLLBACK",nullptr,nullptr,nullptr);throw;}
    }
    void migrate(){
        {
            Query schema(db,"PRAGMA user_version");
            if(!schema.row()||schema.num()!=0)return;
        }
        // Only untagged heat cells from pre-1.8 databases. Keep totals,
        // snapshots and tagged cells, including ones saved on the same day.
        transaction([&]{
            sql("DELETE FROM stats WHERE g=4 AND f BETWEEN 0 AND 2303;"
                "PRAGMA user_version=1;");
        });
    }
    void getMarks(View& v) {
        Query q(db,"SELECT m.id,m.at,s.f,s.n FROM marks m LEFT JOIN increments s ON s.id=m.id ORDER BY m.id DESC");
        i64 last=-1;
        while(q.row()){
            if(q.num()!=last){last=q.num();v.marks.push_back({q.str(1),{}});}
            v.marks.back().data[int(q.num(2))]=q.num(3);
        }
    }
public:
    Store()=default;
    uint64_t revision()const{return version;}
    Store(const Store&)=delete;
    ~Store(){if(db)sqlite3_close_v2(db);}
    void open(const Str& file) {
        checkSql(db,sqlite3_open16(file.c_str(),&db));
        sqlite3_busy_timeout(db,2000);
        sql("PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL; PRAGMA foreign_keys=ON; PRAGMA secure_delete=ON;"
            "CREATE TABLE IF NOT EXISTS stats(d INTEGER,h INTEGER,g INTEGER,name TEXT,f INTEGER,n INTEGER,"
            "PRIMARY KEY(g,d,h,name,f)) WITHOUT ROWID;"
            "CREATE TABLE IF NOT EXISTS config(k TEXT PRIMARY KEY, v TEXT);"
            "CREATE TABLE IF NOT EXISTS app_icons(name TEXT PRIMARY KEY COLLATE NOCASE, bgra BLOB NOT NULL);"
            "CREATE TABLE IF NOT EXISTS app_names(name TEXT PRIMARY KEY COLLATE NOCASE, title TEXT NOT NULL);"
            "CREATE TABLE IF NOT EXISTS marks(id INTEGER PRIMARY KEY,at TEXT);"
            "CREATE TABLE IF NOT EXISTS increments(id INTEGER REFERENCES marks(id) ON DELETE CASCADE,f INTEGER,n INTEGER,PRIMARY KEY(id,f));"
            "CREATE TABLE IF NOT EXISTS boots(id INTEGER PRIMARY KEY,d INTEGER,at TEXT,ms INTEGER);");
        migrate();
    }
    AppImages loadIcons() {
        AppImages images;
        Query q(db,"SELECT name,bgra FROM app_icons WHERE length(bgra)=? AND length(name)<=255 ORDER BY rowid DESC LIMIT ?");
        q.bind(1,iconBytes);q.bind(2,iconLimit);
        while(q.row()){
            auto data=q.pixels(1);
            if(!data.empty())images.emplace(q.str(),std::move(data));
        }
        return images;
    }
    map<Str,Str> loadAppNames(){
        map<Str,Str> titles;
        Query q(db,"SELECT name,title FROM app_names WHERE length(name)<=255 AND length(title) BETWEEN 1 AND 160 ORDER BY rowid DESC LIMIT ?");
        q.bind(1,iconLimit);
        while(q.row())titles.emplace(q.str(),q.str(1));
        return titles;
    }
    void saveIcons(const AppImages& images,const map<Str,Str>& titles={}){
        if(images.empty()&&titles.empty())return;
        transaction([&]{
            // Only persist icons for names already represented in the statistics.
            Query put(db,"INSERT OR REPLACE INTO app_icons(name,bgra) SELECT ?1,?2 "
                         "WHERE EXISTS(SELECT 1 FROM stats WHERE g IN (1,6) AND name=?1 COLLATE NOCASE)");
            for(const auto& [name,data]:images)if(data.size()==iconBytes){
                put.bind(1,name);put.pixels(2,data);put.run();
            }
            Query trim(db,"DELETE FROM app_icons WHERE rowid IN (SELECT rowid FROM app_icons ORDER BY rowid DESC LIMIT -1 OFFSET ?)");
            trim.bind(1,iconLimit);trim.run();
            Query label(db,"INSERT OR REPLACE INTO app_names(name,title) SELECT ?1,?2 "
                           "WHERE EXISTS(SELECT 1 FROM stats WHERE g IN (1,6) AND name=?1 COLLATE NOCASE)");
            for(auto& [name,title]:titles)if(!title.empty()){
                label.bind(1,name);label.bind(2,title);label.run();
            }
            Query prune(db,"DELETE FROM app_names WHERE rowid IN (SELECT rowid FROM app_names ORDER BY rowid DESC LIMIT -1 OFFSET ?)");
            prune.bind(1,iconLimit);prune.run();
        },false);
    }
    Options loadOptions() {
        Options o;
        Query q(db,"SELECT k,v FROM config");
        map<Str,Str> m;
        while(q.row())m[q.str()]=q.str(1);
        o.each([&](const char* k,auto& value){
            auto i=m.find(wide(k));
            if(i!=m.end())value=_wtoi(i->second.c_str());
        });
        o.ppi=std::clamp(o.ppi,30,1000);
        o.idleMinutes=std::clamp(o.idleMinutes,1,180);
        // Older releases only had a daily toggle. Preserve both of its states.
        if(!m.contains(L"snapshotHours")&&m.contains(L"autoMark"))
            o.snapshotHours=m[L"autoMark"]==L"1"?24:0;
        o.snapshotHours=snapshotIntervals[snapshotIndex(o.snapshotHours)];
        o.ignore=m[L"ignore"];o.parseExcluded();
        o.enabled=o.enabled&&o.consent;
        return o;
    }
    void saveOptions(Options& o) {
        transaction([&]{
            Query q(db,"INSERT OR REPLACE INTO config VALUES(?,?)");
            o.each([&](const char* k,auto& value){
                q.bind(1,wide(k));q.bind(2,to_wstring(value));q.run();
            });
            q.bind(1,L"autoMark");q.bind(2,to_wstring(o.snapshotHours>0));q.run();
            q.bind(1,L"ignore");q.bind(2,o.ignore);q.run();
        });
    }
    void flush(Batch& batch,const Boot* boot=nullptr) {
        if(batch.empty()&&!boot)return;
        transaction([&]{
            Query q(db,"INSERT INTO stats VALUES(?,?,?,?,?,?) ON CONFLICT(g,d,h,name,f) DO UPDATE SET n=n+excluded.n");
            for(const auto& [p,n]:batch) {
                if(p.group==Heat&&!isHeatField(p.field))continue;
                q.bind(1,p.day);q.bind(2,p.hour);q.bind(3,p.group);q.bind(4,p.name);
                q.bind(5,p.field);q.bind(6,n);q.run();
            }
            if(boot) {
                Query b(db,"INSERT INTO boots VALUES(?,?,?,?) ON CONFLICT(id) DO UPDATE SET ms=max(ms,excluded.ms)");
                b.bind(1,boot->id);b.bind(2,boot->day);b.bind(3,boot->time);b.bind(4,boot->longest);b.run();
            }
        });
        batch.clear();
    }
    Boot identifyBoot(Boot b) {
        Query q(db,"SELECT id,d,at,ms FROM boots WHERE abs(id-?)<60 ORDER BY abs(id-?) LIMIT 1");
        q.bind(1,b.id);q.bind(2,b.id);
        if(q.row())return {q.num(),int(q.num(1)),q.str(2),std::max(q.num(3),b.longest)};
        return b;
    }
    int firstDay(int now) {
        Query q(db,"SELECT coalesce(min(d),?) FROM stats WHERE g=0");
        q.bind(1,now);q.row();return int(q.num());
    }
    int lastHour(int fallback) {
        Query q(db,"SELECT d,h FROM stats WHERE g=0 ORDER BY d DESC,h DESC LIMIT 1");
        return q.row()?int(q.num()*24+q.num(1)):fallback;
    }
    // Load the heavy histograms only on the pages that display them.
    View read(Range r,int now,const Str& filter,int detail=-1,bool withHistory=true) {
        View v;
        v.range=r;
        v.first=firstDay(now);
        Query t(db,"SELECT d,h,f,n FROM stats WHERE g=0");
        while(t.row())v.add(int(t.num()),int(t.num(1)),Total,L"",int(t.num(2)),t.num(3),now,filter);
        Query q(db,"SELECT d,h,g,name,f,n FROM stats WHERE d BETWEEN ? AND ? AND (g=1 OR g=?)");
        q.bind(1,r.a);q.bind(2,r.b);q.bind(3,detail==Heat?-1:detail);
        while(q.row())v.add(int(q.num()),int(q.num(1)),int(q.num(2)),q.str(3),int(q.num(4)),q.num(5),now,filter);
        // Combine long ranges into a sparse histogram in SQLite.
        if(detail==Heat){
            Query cells(db,filter.empty()?
                "SELECT f,sum(n) FROM stats WHERE g=? AND d BETWEEN ? AND ? GROUP BY f":
                "SELECT f,sum(n) FROM stats WHERE g=? AND d BETWEEN ? AND ? AND name=? GROUP BY f");
            cells.bind(1,Heat);cells.bind(2,r.a);cells.bind(3,r.b);
            if(!filter.empty())cells.bind(4,filter);
            while(cells.row())v.addHeat(int(cells.num()),cells.num(1));
        }
        Query b(db,"SELECT id,d,at,ms FROM boots ORDER BY id DESC");
        while(b.row())v.boots.push_back({b.num(),int(b.num(1)),b.str(2),b.num(3)});
        // Avoid loading years of hourly snapshots on every dashboard refresh.
        if(withHistory)getMarks(v);
        if(!archiveLoaded){archived=archivedTotals();archiveLoaded=true;}
        v.pending=v.all-archived;
        return v;
    }
    bool mark(const Str& at) {
        // Compute and commit the increment against the same durable totals.
        bool saved=false;
        transaction([&]{
            Stats s;
            Query q(db,"SELECT f,sum(n) FROM stats WHERE g=0 GROUP BY f");
            while(q.row())s[int(q.num())]=q.num(1);
            s=s-archivedTotals();
            if(s.empty())return;
            Query m(db,"INSERT INTO marks(at) VALUES(?)");m.bind(1,at);m.run();
            Query add(db,"INSERT INTO increments VALUES((SELECT max(id) FROM marks),?,?)");
            for(int i=0;i<Count;++i)if(s[i]>0){add.bind(1,i);add.bind(2,s[i]);add.run();}
            saved=true;
        });
        if(saved)archiveLoaded=false;
        return saved;
    }
    void purgeHeat(int before) {
        Query q(db,"DELETE FROM stats WHERE g=? AND d<?");
        q.bind(1,Heat);q.bind(2,before);q.run();++version;
    }
    // 1=input, 2=network, 3=uptime, 4=all. Keep other snapshot fields intact.
    void clear(int domain) {
        transaction([&]{
            if(domain==4)sql("DELETE FROM stats; DELETE FROM boots; DELETE FROM marks; DELETE FROM app_icons; DELETE FROM app_names;");
            else {
                if(domain==1)sql("DELETE FROM stats WHERE g IN (2,3,4) OR (g IN (0,1) AND f BETWEEN 0 AND 9);"
                                 "DELETE FROM increments WHERE f BETWEEN 0 AND 9;");
                if(domain==2)sql("DELETE FROM stats WHERE g>=5 OR (g=0 AND f IN (10,11));"
                                 "DELETE FROM increments WHERE f IN (10,11);");
                if(domain==3)sql("DELETE FROM boots; DELETE FROM stats WHERE g IN (0,1) AND f BETWEEN 12 AND 14;"
                                 "DELETE FROM increments WHERE f BETWEEN 12 AND 14;");
                sql("DELETE FROM marks WHERE id NOT IN (SELECT id FROM increments)");
                sql("DELETE FROM app_icons WHERE name NOT IN (SELECT name FROM stats WHERE g IN (1,6))");
                sql("DELETE FROM app_names WHERE name NOT IN (SELECT name FROM stats WHERE g IN (1,6))");
            }
        });
        archiveLoaded=false;
        sql("PRAGMA wal_checkpoint(TRUNCATE)");
    }
    void backup(const Str& file) {
        sqlite3* dest=nullptr;
        int rc=sqlite3_open16(file.c_str(),&dest);
        if(!rc) {
            auto job=sqlite3_backup_init(dest,"main",db,"main");
            if(job) {
                int step=sqlite3_backup_step(job,-1);
                rc=sqlite3_backup_finish(job);
                if(step!=101)rc=step;
            } else rc=1;
        }
        if(dest)sqlite3_close_v2(dest);
        if(rc)throw std::runtime_error("SQLite backup failed");
    }
};
} // namespace lp
