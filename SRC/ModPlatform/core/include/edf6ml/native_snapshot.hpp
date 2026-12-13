#pragma once
#include <algorithm>
#include <atomic>
#include <exception>
#include <map>
#include <new>
#include <thread>
#include <cstdint>
#include <charconv>
#include <set>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include "edf6ml/sha256_tiny.hpp"
#include "edf6ml/native_usn_index.hpp"

namespace edf6ml::core::snapshot {
namespace fs=std::filesystem;
inline constexpr std::string_view kFormat="EDF6ML_NATIVE_SOURCE_SNAPSHOT_V3";
struct Row { char kind{'M'};std::string rel;std::uint64_t size{};std::int64_t mtime{};std::string sha256; };
inline std::string hex(std::string_view s){static constexpr char d[]="0123456789abcdef";std::string o;o.resize(s.size()*2);for(std::size_t i=0;i<s.size();++i){auto c=(unsigned char)s[i];o[i*2]=d[c>>4];o[i*2+1]=d[c&15];}return o;}
inline int nib(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;}
inline std::string unhex(std::string_view s){if(s.size()%2)throw std::runtime_error("snapshot bad hex");std::string o;o.reserve(s.size()/2);for(std::size_t i=0;i<s.size();i+=2){int a=nib(s[i]),b=nib(s[i+1]);if(a<0||b<0)throw std::runtime_error("snapshot bad hex");o.push_back(char((a<<4)|b));}return o;}
inline std::string fold(std::string s){for(auto&c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
inline std::string utf8(const fs::path&p){auto u=p.generic_u8string();return {reinterpret_cast<const char*>(u.data()),u.size()};}
inline fs::path path_from_utf8(std::string_view s){std::u8string u;u.reserve(s.size());for(unsigned char c:s)u.push_back(static_cast<char8_t>(c));return fs::path(u);}
inline bool windows_reserved(std::string_view q){if(q.empty()||q.back()=='.'||q.back()==' ')return true;auto dot=q.find('.');auto base=fold(std::string(q.substr(0,dot)));if(base=="con"||base=="prn"||base=="aux"||base=="nul"||base=="conin$"||base=="conout$")return true;if(base.size()==4&&(base.rfind("com",0)==0||base.rfind("lpt",0)==0)&&base[3]>='1'&&base[3]<='9')return true;return false;}
inline void validate_rel(std::string_view rel,char kind){if(kind=='R'){if(!rel.empty())throw std::runtime_error("snapshot root row path must be empty");return;}if(rel.empty()||rel.front()=='/'||rel.front()=='\\'||rel.find('\\')!=std::string_view::npos||rel.find(':')!=std::string_view::npos||rel.find('\0')!=std::string_view::npos)throw std::runtime_error("snapshot unsafe path");std::size_t p=0;while(p<rel.size()){auto e=rel.find('/',p);if(e==std::string_view::npos)e=rel.size();auto q=rel.substr(p,e-p);if(q.empty()||q=="."||q==".."||windows_reserved(q))throw std::runtime_error("snapshot unsafe path");for(unsigned char c:q)if(c<0x20||c==0x7f||c=='<'||c=='>'||c=='"'||c=='|'||c=='?'||c=='*')throw std::runtime_error("snapshot unsafe path");p=e+1;}}
template<class T>inline T parse_int(std::string_view x,const char*what){T v{};auto[r,e]=std::from_chars(x.data(),x.data()+x.size(),v);if(e!=std::errc{}||r!=x.data()+x.size())throw std::runtime_error(std::string("snapshot bad ")+what);return v;}
inline bool suffix_ci(std::string_view s,std::string_view suf){if(s.size()<suf.size())return false;auto o=s.size()-suf.size();for(std::size_t i=0;i<suf.size();++i){char a=s[o+i],b=suf[i];if(a>='A'&&a<='Z')a=char(a+32);if(b>='A'&&b<='Z')b=char(b+32);if(a!=b)return false;}return true;}
inline std::int64_t mt(const fs::path&p){return fs::last_write_time(p).time_since_epoch().count();}
inline std::string file_sha(const fs::path&p){auto h=filehash::sha256(p);static constexpr char d[]="0123456789abcdef";std::string o(64,'0');for(std::size_t i=0;i<h.size();++i){o[i*2]=d[h[i]>>4];o[i*2+1]=d[h[i]&15];}return o;}
// Only reuse hashes for matching NTFS change records. Independent
// files can be read concurrently. Keep failures in input order for reproducible errors.
template<class Work>
inline void for_files(const std::vector<Row>&rows,Work work){
    std::vector<std::size_t> files;
    for(std::size_t i=0;i<rows.size();++i)if(rows[i].kind=='F')files.push_back(i);
    const auto workers=std::min<std::size_t>({4,std::thread::hardware_concurrency(),files.size()});
    const bool fewSmall=files.size()<8&&std::count_if(files.begin(),files.end(),
        [&](auto i){return rows[i].size>=1024*1024;})<2;
    if(workers<2||fewSmall){
        for(auto i:files)work(i);
        return;
    }
    std::stable_sort(files.begin(),files.end(),[&](auto a,auto b){return rows[a].size>rows[b].size;});
    std::atomic<std::size_t> next{0};
    std::vector<std::exception_ptr> errors(rows.size());
    auto run=[&]{
        for(;;){
            const auto j=next.fetch_add(1,std::memory_order_relaxed);
            if(j>=files.size())return;
            auto i=files[j];
            try{work(i);}catch(...){errors[i]=std::current_exception();}
        }
    };
    std::vector<std::thread> pool;
    pool.reserve(workers-1);
    try{for(std::size_t i=1;i<workers;++i)pool.emplace_back(run);}
    catch(const std::system_error&){ /* Finish with the workers already started. */ }
    catch(const std::bad_alloc&){ /* Do not unwind past joinable threads. */ }
    run();
    for(auto&thread:pool)thread.join();
    for(const auto&e:errors)if(e)std::rethrow_exception(e);
}

// Exact paths from the current preparation only. Unindexed and archive-extracted
// files still go through their normal hash path.
struct FileIndex {
    std::map<fs::path,std::string> files;
    FileIndex(const fs::path&mods,const std::vector<Row>&rows){
        for(const auto&r:rows)if(r.kind=='F'&&(r.rel.starts_with("MissionBundles/")||
                r.rel.starts_with("Packages/")||r.rel.starts_with(".edf6ml/shared-assets/")))
            files.emplace(mods/path_from_utf8(r.rel),r.sha256);
    }
    std::string digest(const fs::path&p)const{
        auto it=files.find(p);
        return it!=files.end()?it->second:file_sha(p);
    }
};
inline Row make(char k,std::string rel,const fs::path&p={},usn::Index* index=nullptr){
    if(k=='M')return {k,std::move(rel),0,0,{}};
    std::error_code ec;
    auto st=fs::symlink_status(p,ec);
    if(ec||fs::is_symlink(st))throw std::runtime_error("snapshot refuses symlink/missing: "+p.string());
    const auto sz=k=='F'?fs::file_size(p):0;
    return {k,std::move(rel),sz,mt(p),k=='F'?(index&&sz>=usn::min_bytes?index->digest(p,sz):file_sha(p)):std::string{}};
}
inline void walk(std::vector<Row>&rows,const fs::path&mods,std::string rootRel,bool exclude_runtime=false,usn::Index* index=nullptr){
    validate_rel(rootRel,'D');
    auto root=mods/path_from_utf8(rootRel);
    if(!fs::exists(root)){rows.push_back({'M',rootRel,0,0,{}});return;}
#ifdef _WIN32
    const auto rootAttrs=GetFileAttributesW(root.c_str());
    if(rootAttrs==INVALID_FILE_ATTRIBUTES||(rootAttrs&FILE_ATTRIBUTE_REPARSE_POINT))
        throw std::runtime_error("snapshot unsafe root: "+root.string());
#endif
    if(!fs::is_directory(root)||fs::is_symlink(root))throw std::runtime_error("snapshot expected directory: "+root.string());
    rows.push_back(make('D',rootRel,root));
    std::vector<Row> pending;
    for(auto it=fs::recursive_directory_iterator(root);it!=fs::recursive_directory_iterator();++it){
        const auto&p=it->path();
        if(exclude_runtime&&p.parent_path()==root&&p.filename()=="_runtime"&&it->is_directory()){
            it.disable_recursion_pending();
            continue;
        }
        if(it->is_symlink())throw std::runtime_error("snapshot symlink: "+p.string());
#ifdef _WIN32
        auto attrs=GetFileAttributesW(p.c_str());
        if(attrs==INVALID_FILE_ATTRIBUTES||(attrs&FILE_ATTRIBUTE_REPARSE_POINT))
            throw std::runtime_error("snapshot unsafe entry: "+p.string());
#endif
        auto rel=utf8(p.lexically_relative(mods));
        if(it->is_directory())rows.push_back(make('D',std::move(rel),p));
        else if(it->is_regular_file())pending.push_back({'F',std::move(rel),it->file_size(),
            static_cast<std::int64_t>(it->last_write_time().time_since_epoch().count()),{}});
    }
    for_files(pending,[&](std::size_t i){
        auto&row=pending[i];
        const auto path=mods/path_from_utf8(row.rel);
        row.sha256=index&&row.size>=usn::min_bytes?index->digest(path,row.size):file_sha(path);
    });
    for(auto&r:pending)rows.push_back(std::move(r));
}
inline std::vector<Row> normalize(std::vector<Row> rows){std::sort(rows.begin(),rows.end(),[](const Row&a,const Row&b){auto x=fold(a.rel),y=fold(b.rel);return x==y?a.kind<b.kind:x<y;});std::vector<Row> out;out.reserve(rows.size());for(const auto&r:rows){if(!out.empty()&&fold(out.back().rel)==fold(r.rel)){if(out.back().rel!=r.rel||out.back().kind!=r.kind||out.back().size!=r.size||out.back().mtime!=r.mtime||out.back().sha256!=r.sha256)throw std::runtime_error("snapshot case/path collision: "+r.rel);continue;}out.push_back(r);}return out;}
inline void append_path(std::vector<Row>&rows,const fs::path&mods,std::string rel,usn::Index* index=nullptr){std::replace(rel.begin(),rel.end(),'\\','/');try{validate_rel(rel,'D');}catch(...){throw std::runtime_error("snapshot unsafe extra path: "+rel);}auto root=mods/path_from_utf8(rel);std::error_code ec;auto st=fs::symlink_status(root,ec);if(ec||!fs::exists(st)){rows.push_back({'M',std::move(rel),0,0,{}});return;}if(fs::is_symlink(st))throw std::runtime_error("snapshot extra path symlink: "+root.string());if(fs::is_regular_file(st)){rows.push_back(make('F',std::move(rel),root,index));return;}if(!fs::is_directory(st))throw std::runtime_error("snapshot extra path type: "+root.string());walk(rows,mods,std::move(rel),false,index);}
inline bool is_legacy_mml_rel(std::string_view rel){
    auto firstEnd=rel.find('/');auto first=fold(std::string(rel.substr(0,firstEnd)));
    if(first==".edf6ml"||first=="packages"||first=="missionbundles")return false;
    auto slash=rel.find_last_of('/');auto fn=fold(std::string(rel.substr(slash==std::string_view::npos?0:slash+1)));
    return suffix_ci(fn,"mod_config_data.json");
}
inline bool is_legacy_mission_meta_rel(std::string_view rel){
    auto slash=rel.find('/');if(slash==std::string_view::npos||fold(std::string(rel.substr(0,slash)))!="mission")return false;
    auto fn=fold(std::string(rel.substr(rel.find_last_of('/')+1)));
    return fn.rfind("missionlist_missionpack",0)==0&&suffix_ci(fn,".sgo");
}
inline bool is_legacy_pack_root_rel(std::string_view rel){
    auto f=fold(std::string(rel));
    if(f.size()!=21||f.rfind("mission/missionpack",0)!=0)return false;
    if(f[19]<'0'||f[19]>'9'||f[20]<'0'||f[20]>'9')return false;
    const int slot=(f[19]-'0')*10+(f[20]-'0');return slot>=3&&slot<=99;
}
inline std::set<std::string> discovery_inventory_from_rows(const std::vector<Row>&rows){
    std::set<std::string> out;
    for(const auto&r:rows){
        if(r.kind=='F'&&(is_legacy_mml_rel(r.rel)||is_legacy_mission_meta_rel(r.rel)))out.insert(fold(r.rel));
        if(r.kind=='D'&&is_legacy_pack_root_rel(r.rel))out.insert(fold(r.rel));
    }
    return out;
}
inline std::set<std::string> discovery_inventory_current(const fs::path&mods){
    std::set<std::string> out;
    if(!fs::is_directory(mods))return out;
    for(auto it=fs::recursive_directory_iterator(mods);it!=fs::recursive_directory_iterator();++it){
        const auto p=it->path();auto rel=utf8(fs::relative(p,mods));
        const auto first=fold(rel.substr(0,rel.find('/')));
        if(it->is_directory()&&p.parent_path()==mods&&(first==".edf6ml"||first=="packages"||first=="missionbundles")){it.disable_recursion_pending();continue;}
        if(fs::is_symlink(p))continue; // unrelated legacy/runtime links are not preparation inputs
        if(it->is_regular_file()&&(is_legacy_mml_rel(rel)||is_legacy_mission_meta_rel(rel)))out.insert(fold(rel));
        if(it->is_directory()&&is_legacy_pack_root_rel(rel))out.insert(fold(rel));
    }
    return out;
}
inline std::vector<Row> collect(const fs::path&mods,usn::Index* index=nullptr){
    std::vector<Row> rows;std::error_code ec;fs::create_directories(mods,ec);if(ec)throw std::runtime_error("cannot create Mods root");
    // Structural sentinel only.  The Mods directory mtime is deliberately not a
    // freshness authority: arbitrary plugins/logs may create or remove unrelated
    // files during a normal EDF6 run.
    rows.push_back({'R',"",0,0,{}});
    walk(rows,mods,"Packages",false,index);walk(rows,mods,"MissionBundles",true,index);
    auto state=mods/".edf6ml"/"state"/"PACKAGE_STATE.json";rows.push_back(fs::is_regular_file(state)?make('F',".edf6ml/state/PACKAGE_STATE.json",state,index):Row{'M',".edf6ml/state/PACKAGE_STATE.json",0,0,{}});
    auto decisions=mods/".edf6ml"/"state"/"CONFLICT_RESOLUTIONS.json";rows.push_back(fs::is_regular_file(decisions)?make('F',".edf6ml/state/CONFLICT_RESOLUTIONS.json",decisions,index):Row{'M',".edf6ml/state/CONFLICT_RESOLUTIONS.json",0,0,{}});
    // Legacy discovery is content-selective.  Record only files that actually
    // participate in MML or loose MissionPack discovery.  Do not record mtimes of
    // ordinary Mods subdirectories: runtime churn in a third-party mod must not
    // force a full regeneration on the next launch.
    if(fs::is_directory(mods)){
        for(auto it=fs::recursive_directory_iterator(mods);it!=fs::recursive_directory_iterator();++it){
            const auto p=it->path();auto rel=utf8(fs::relative(p,mods));
            const auto first=fold(rel.substr(0,rel.find('/')));
            if(it->is_directory()&&p.parent_path()==mods&&(first==".edf6ml"||first=="packages"||first=="missionbundles")){it.disable_recursion_pending();continue;}
            if(fs::is_symlink(p))continue;
            if(it->is_regular_file()&&(is_legacy_mml_rel(rel)||is_legacy_mission_meta_rel(rel)))rows.push_back(make('F',rel,p,index));
        }
    }
    // CONFIG-less MissionBundle safety depends on a flat global CONFIG.SGO.
    fs::path cfg;bool have=false;if(fs::is_directory(mods))for(const auto&e:fs::directory_iterator(mods))if(e.is_directory()&&fold(utf8(e.path().filename()))=="defaultpackage")for(const auto&f:fs::directory_iterator(e.path()))if(f.is_regular_file()&&fold(utf8(f.path().filename()))=="config.sgo"){cfg=f.path();have=true;break;}
    rows.push_back(have?make('F',"DefaultPackage/CONFIG.SGO",cfg,index):Row{'M',"DefaultPackage/CONFIG.SGO",0,0,{}});
    return normalize(std::move(rows));
}
inline std::string encode(const std::vector<Row>&rows){std::string o(kFormat);o.push_back('\n');for(const auto&r:rows){o.push_back(r.kind);o.push_back('\t');o+=hex(r.rel);o.push_back('\t');o+=std::to_string(r.size);o.push_back('\t');o+=std::to_string(r.mtime);o.push_back('\t');o+=r.sha256.empty()?"-":r.sha256;o.push_back('\n');}o+="EOF\n";return o;}
inline std::vector<Row> decode(std::string_view s){std::vector<Row>rows;std::set<std::string>seen;std::size_t pos=0;auto line=[&](){auto e=s.find('\n',pos);auto v=s.substr(pos,e==std::string_view::npos?s.size()-pos:e-pos);if(!v.empty()&&v.back()=='\r')v.remove_suffix(1);pos=e==std::string_view::npos?s.size()+1:e+1;return v;};if(line()!=kFormat)throw std::runtime_error("snapshot bad header");bool eof=false;for(;;){if(pos>s.size())throw std::runtime_error("snapshot missing EOF");auto l=line();if(l=="EOF"){eof=true;break;}if(l.empty())throw std::runtime_error("snapshot empty row");auto a=l.find('\t'),b=a==std::string_view::npos?a:l.find('\t',a+1),c=b==std::string_view::npos?b:l.find('\t',b+1),d=c==std::string_view::npos?c:l.find('\t',c+1);if(a!=1||b==std::string_view::npos||c==std::string_view::npos||d==std::string_view::npos)throw std::runtime_error("snapshot bad row");Row r;r.kind=l[0];if(std::string_view("RFDM").find(r.kind)==std::string_view::npos)throw std::runtime_error("snapshot bad kind");r.rel=unhex(l.substr(a+1,b-a-1));validate_rel(r.rel,r.kind);r.size=parse_int<std::uint64_t>(l.substr(b+1,c-b-1),"size");r.mtime=parse_int<std::int64_t>(l.substr(c+1,d-c-1),"mtime");auto hs=l.substr(d+1);if(hs!="-")r.sha256=std::string(hs);if((r.kind=='R'||r.kind=='D')&&r.size!=0)throw std::runtime_error("snapshot directory size must be zero");if(r.kind=='M'&&(r.size!=0||r.mtime!=0))throw std::runtime_error("snapshot missing row metadata must be zero");if(r.kind=='F'){if(r.sha256.size()!=64||!std::all_of(r.sha256.begin(),r.sha256.end(),[](char x){return (x>='0'&&x<='9')||(x>='a'&&x<='f');}))throw std::runtime_error("snapshot file SHA invalid");}else if(!r.sha256.empty())throw std::runtime_error("snapshot non-file SHA forbidden");auto key=fold(r.rel);if(!seen.insert(key).second)throw std::runtime_error("snapshot duplicate/case-colliding path: "+r.rel);rows.push_back(std::move(r));}if(!eof)throw std::runtime_error("snapshot missing EOF");if(pos<=s.size()&&!s.substr(pos).empty())throw std::runtime_error("snapshot trailing data");std::size_t roots=0;for(const auto&r:rows)if(r.kind=='R')++roots;if(roots!=1)throw std::runtime_error("snapshot requires exactly one root row");return rows;}
inline bool check(const fs::path&mods,std::string_view data,std::string*reason=nullptr,usn::Index* index=nullptr){try{
    auto rows=decode(data);
    const auto expectedDiscovery=discovery_inventory_from_rows(rows);
    const auto currentDiscovery=discovery_inventory_current(mods);
    if(expectedDiscovery!=currentDiscovery){
        if(reason){
            for(const auto&x:currentDiscovery)if(!expectedDiscovery.count(x)){*reason="discovery-appeared:"+x;return false;}
            for(const auto&x:expectedDiscovery)if(!currentDiscovery.count(x)){*reason="discovery-missing:"+x;return false;}
            *reason="discovery-set";
        }
        return false;
    }
    // Check package edits before streaming potentially very large mission assets.
    // Keep the serialized snapshot and its generation identity unchanged.
    std::stable_partition(rows.begin(),rows.end(),[](const Row&r){
        return r.rel=="Packages"||r.rel.starts_with("Packages/");
    });
    auto metadata_error=[&](const Row&r)->std::string{
        const auto p=r.kind=='R'?mods:mods/path_from_utf8(r.rel);
        std::error_code ec;
        auto st=fs::symlink_status(p,ec);
        const bool exists=!ec&&fs::exists(st);
        if(r.kind=='M')return exists?"appeared:"+r.rel:std::string{};
        if(!exists||fs::is_symlink(st))return "missing:"+r.rel;
        if((r.kind=='D'||r.kind=='R')&&!fs::is_directory(st))return "type:"+r.rel;
        if(r.kind=='F'&&!fs::is_regular_file(st))return "type:"+r.rel;
        if(r.kind=='F'&&fs::file_size(p)!=r.size)return "size:"+r.rel;
        if(r.kind!='R'&&mt(p)!=r.mtime)return "mtime:"+r.rel;
        return {};
    };
    // Small package edits should avoid launching workers or opening any large assets.
    const auto direct=[](const Row&r){return r.kind!='F'||r.rel.starts_with("Packages/");};
    for(const auto&r:rows)if(direct(r)){
        auto error=metadata_error(r);
        if(!error.empty()){if(reason)*reason=std::move(error);return false;}
    }
    std::vector<std::string> errors(rows.size());
    for_files(rows,[&](std::size_t i){
        const auto&r=rows[i];
        if(!direct(r)){
            errors[i]=metadata_error(r);
            if(!errors[i].empty())return;
        }
        const auto p=mods/path_from_utf8(r.rel);
        const bool changed=index&&r.size>=usn::min_bytes?index->digest(p,r.size)!=r.sha256:file_sha(p)!=r.sha256;
        if(changed)errors[i]="sha256:"+r.rel;
    });
    for(const auto&error:errors)if(!error.empty()){
        if(reason)*reason=error;
        return false;
    }
    if(reason)*reason="fresh";
    return true;
}catch(const std::exception&e){if(reason)*reason=e.what();return false;}}
inline bool check_file(const fs::path&mods,const fs::path&snapshot,std::string*reason=nullptr,usn::Index* index=nullptr){std::ifstream f(snapshot,std::ios::binary);if(!f){if(reason)*reason="missing-snapshot";return false;}std::string s((std::istreambuf_iterator<char>(f)),{});return check(mods,s,reason,index);}
}
