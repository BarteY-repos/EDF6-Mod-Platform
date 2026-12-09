#pragma once
#include <algorithm>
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
inline std::string file_sha(const fs::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("snapshot cannot hash file: "+p.string());mppp::sha256tiny::Ctx c;mppp::sha256tiny::init(c);std::array<char,1<<16>b{};for(;;){f.read(b.data(),std::streamsize(b.size()));auto n=f.gcount();if(n>0)mppp::sha256tiny::update(c,b.data(),std::size_t(n));if(!f)break;}if(!f.eof())throw std::runtime_error("snapshot read error: "+p.string());auto h=mppp::sha256tiny::final(c);static constexpr char d[]="0123456789abcdef";std::string o(64,'0');for(std::size_t i=0;i<h.size();++i){o[i*2]=d[h[i]>>4];o[i*2+1]=d[h[i]&15];}return o;}
inline Row make(char k,std::string rel,const fs::path&p={}){if(k=='M')return {k,std::move(rel),0,0,{}};std::error_code ec;auto st=fs::symlink_status(p,ec);if(ec||fs::is_symlink(st))throw std::runtime_error("snapshot refuses symlink/missing: "+p.string());const auto sz=k=='F'?fs::file_size(p):0;return {k,std::move(rel),sz,mt(p),k=='F'?file_sha(p):std::string{}};}
inline void walk(std::vector<Row>&rows,const fs::path&mods,std::string rootRel,bool exclude_runtime=false){validate_rel(rootRel,'D');auto root=mods/path_from_utf8(rootRel);if(!fs::exists(root)){rows.push_back({'M',rootRel,0,0,{}});return;}if(!fs::is_directory(root)||fs::is_symlink(root))throw std::runtime_error("snapshot expected directory: "+root.string());rows.push_back(make('D',rootRel,root));for(auto it=fs::recursive_directory_iterator(root);it!=fs::recursive_directory_iterator();++it){auto p=it->path();auto rel=utf8(fs::relative(p,mods));if(exclude_runtime&&p.parent_path()==root&&p.filename()=="_runtime"&&it->is_directory()){it.disable_recursion_pending();continue;}if(fs::is_symlink(p))throw std::runtime_error("snapshot symlink: "+p.string());if(it->is_directory())rows.push_back(make('D',rel,p));else if(it->is_regular_file())rows.push_back(make('F',rel,p));}}
inline std::vector<Row> normalize(std::vector<Row> rows){std::sort(rows.begin(),rows.end(),[](const Row&a,const Row&b){auto x=fold(a.rel),y=fold(b.rel);return x==y?a.kind<b.kind:x<y;});std::vector<Row> out;out.reserve(rows.size());for(const auto&r:rows){if(!out.empty()&&fold(out.back().rel)==fold(r.rel)){if(out.back().rel!=r.rel||out.back().kind!=r.kind||out.back().size!=r.size||out.back().mtime!=r.mtime||out.back().sha256!=r.sha256)throw std::runtime_error("snapshot case/path collision: "+r.rel);continue;}out.push_back(r);}return out;}
inline void append_path(std::vector<Row>&rows,const fs::path&mods,std::string rel){std::replace(rel.begin(),rel.end(),'\\','/');try{validate_rel(rel,'D');}catch(...){throw std::runtime_error("snapshot unsafe extra path: "+rel);}auto root=mods/path_from_utf8(rel);std::error_code ec;auto st=fs::symlink_status(root,ec);if(ec||!fs::exists(st)){rows.push_back({'M',std::move(rel),0,0,{}});return;}if(fs::is_symlink(st))throw std::runtime_error("snapshot extra path symlink: "+root.string());if(fs::is_regular_file(st)){rows.push_back(make('F',std::move(rel),root));return;}if(!fs::is_directory(st))throw std::runtime_error("snapshot extra path type: "+root.string());walk(rows,mods,std::move(rel));}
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
inline std::vector<Row> collect(const fs::path&mods){
    std::vector<Row> rows;std::error_code ec;fs::create_directories(mods,ec);if(ec)throw std::runtime_error("cannot create Mods root");
    // Structural sentinel only.  The Mods directory mtime is deliberately not a
    // freshness authority: arbitrary plugins/logs may create or remove unrelated
    // files during a normal EDF6 run.
    rows.push_back({'R',"",0,0,{}});
    walk(rows,mods,"Packages");walk(rows,mods,"MissionBundles",true);
    auto state=mods/".edf6ml"/"state"/"PACKAGE_STATE.json";rows.push_back(fs::is_regular_file(state)?make('F',".edf6ml/state/PACKAGE_STATE.json",state):Row{'M',".edf6ml/state/PACKAGE_STATE.json",0,0,{}});
    auto decisions=mods/".edf6ml"/"state"/"CONFLICT_RESOLUTIONS.json";rows.push_back(fs::is_regular_file(decisions)?make('F',".edf6ml/state/CONFLICT_RESOLUTIONS.json",decisions):Row{'M',".edf6ml/state/CONFLICT_RESOLUTIONS.json",0,0,{}});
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
            if(it->is_regular_file()&&(is_legacy_mml_rel(rel)||is_legacy_mission_meta_rel(rel)))rows.push_back(make('F',rel,p));
        }
    }
    // CONFIG-less MissionBundle safety depends on a flat global CONFIG.SGO.
    fs::path cfg;bool have=false;if(fs::is_directory(mods))for(const auto&e:fs::directory_iterator(mods))if(e.is_directory()&&fold(utf8(e.path().filename()))=="defaultpackage")for(const auto&f:fs::directory_iterator(e.path()))if(f.is_regular_file()&&fold(utf8(f.path().filename()))=="config.sgo"){cfg=f.path();have=true;break;}
    rows.push_back(have?make('F',"DefaultPackage/CONFIG.SGO",cfg):Row{'M',"DefaultPackage/CONFIG.SGO",0,0,{}});
    return normalize(std::move(rows));
}
inline std::string encode(const std::vector<Row>&rows){std::string o(kFormat);o.push_back('\n');for(const auto&r:rows){o.push_back(r.kind);o.push_back('\t');o+=hex(r.rel);o.push_back('\t');o+=std::to_string(r.size);o.push_back('\t');o+=std::to_string(r.mtime);o.push_back('\t');o+=r.sha256.empty()?"-":r.sha256;o.push_back('\n');}o+="EOF\n";return o;}
inline std::vector<Row> decode(std::string_view s){std::vector<Row>rows;std::set<std::string>seen;std::size_t pos=0;auto line=[&](){auto e=s.find('\n',pos);auto v=s.substr(pos,e==std::string_view::npos?s.size()-pos:e-pos);if(!v.empty()&&v.back()=='\r')v.remove_suffix(1);pos=e==std::string_view::npos?s.size()+1:e+1;return v;};if(line()!=kFormat)throw std::runtime_error("snapshot bad header");bool eof=false;for(;;){if(pos>s.size())throw std::runtime_error("snapshot missing EOF");auto l=line();if(l=="EOF"){eof=true;break;}if(l.empty())throw std::runtime_error("snapshot empty row");auto a=l.find('\t'),b=a==std::string_view::npos?a:l.find('\t',a+1),c=b==std::string_view::npos?b:l.find('\t',b+1),d=c==std::string_view::npos?c:l.find('\t',c+1);if(a!=1||b==std::string_view::npos||c==std::string_view::npos||d==std::string_view::npos)throw std::runtime_error("snapshot bad row");Row r;r.kind=l[0];if(std::string_view("RFDM").find(r.kind)==std::string_view::npos)throw std::runtime_error("snapshot bad kind");r.rel=unhex(l.substr(a+1,b-a-1));validate_rel(r.rel,r.kind);r.size=parse_int<std::uint64_t>(l.substr(b+1,c-b-1),"size");r.mtime=parse_int<std::int64_t>(l.substr(c+1,d-c-1),"mtime");auto hs=l.substr(d+1);if(hs!="-")r.sha256=std::string(hs);if((r.kind=='R'||r.kind=='D')&&r.size!=0)throw std::runtime_error("snapshot directory size must be zero");if(r.kind=='M'&&(r.size!=0||r.mtime!=0))throw std::runtime_error("snapshot missing row metadata must be zero");if(r.kind=='F'){if(r.sha256.size()!=64||!std::all_of(r.sha256.begin(),r.sha256.end(),[](char x){return (x>='0'&&x<='9')||(x>='a'&&x<='f');}))throw std::runtime_error("snapshot file SHA invalid");}else if(!r.sha256.empty())throw std::runtime_error("snapshot non-file SHA forbidden");auto key=fold(r.rel);if(!seen.insert(key).second)throw std::runtime_error("snapshot duplicate/case-colliding path: "+r.rel);rows.push_back(std::move(r));}if(!eof)throw std::runtime_error("snapshot missing EOF");if(pos<=s.size()&&!s.substr(pos).empty())throw std::runtime_error("snapshot trailing data");std::size_t roots=0;for(const auto&r:rows)if(r.kind=='R')++roots;if(roots!=1)throw std::runtime_error("snapshot requires exactly one root row");return rows;}
inline bool check(const fs::path&mods,std::string_view data,std::string*reason=nullptr){try{
    const auto rows=decode(data);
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
    for(const auto&r:rows){auto p=r.kind=='R'?mods:mods/path_from_utf8(r.rel);std::error_code ec;auto st=fs::symlink_status(p,ec);const bool exists=!ec&&fs::exists(st);if(r.kind=='M'){if(exists){if(reason)*reason="appeared:"+r.rel;return false;}continue;}if(!exists||fs::is_symlink(st)){if(reason)*reason="missing:"+r.rel;return false;}if((r.kind=='D'||r.kind=='R')&&!fs::is_directory(st)){if(reason)*reason="type:"+r.rel;return false;}if(r.kind=='F'&&!fs::is_regular_file(st)){if(reason)*reason="type:"+r.rel;return false;}if(r.kind=='F'&&fs::file_size(p)!=r.size){if(reason)*reason="size:"+r.rel;return false;}if(r.kind!='R'&&mt(p)!=r.mtime){if(reason)*reason="mtime:"+r.rel;return false;}if(r.kind=='F'&&file_sha(p)!=r.sha256){if(reason)*reason="sha256:"+r.rel;return false;}}
    if(reason)*reason="fresh";
    return true;
}catch(const std::exception&e){if(reason)*reason=e.what();return false;}}
inline bool check_file(const fs::path&mods,const fs::path&snapshot,std::string*reason=nullptr){std::ifstream f(snapshot,std::ios::binary);if(!f){if(reason)*reason="missing-snapshot";return false;}std::string s((std::istreambuf_iterator<char>(f)),{});return check(mods,s,reason);}
}
