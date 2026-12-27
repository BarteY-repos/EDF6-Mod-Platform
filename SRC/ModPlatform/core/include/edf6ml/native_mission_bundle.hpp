#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "edf6ml/native_dsgo.hpp"
#include "edf6ml/native_json.hpp"
#include "edf6ml/native_hakken.hpp"
#include "edf6ml/native_publish.hpp"
#include "edf6ml/native_rab.hpp"
#include "edf6ml/native_atomic_file.hpp"
#include "edf6ml/native_sgo.hpp"
#include "edf6ml/native_snapshot.hpp"
#include "edf6ml/native_vanilla.hpp"
#include "edf6ml/sha256_tiny.hpp"
namespace edf6ml::core::missionbundle {
namespace fs=std::filesystem;using json::Value;using json::Object;using json::Array;
inline constexpr std::string_view kManifest="edf6-mission-bundle-v1",kRegistry="edf6-mppp-bundle-slot-registry-v1";
struct ModeConfig{std::string path;int source=-1;std::string sha;};
struct LegacyDisplay{std::string name,desc;};
struct LegacyVariant{std::string mode,list,image;std::map<std::string,std::string> txt;std::map<std::string,LegacyDisplay> display;};
struct LegacyImport{bool enabled=false;std::string mission_root;std::vector<LegacyVariant> variants;};
// "mode_limits" of a pack: what differs from the base campaign, per difficulty. Weapon levels are the
// shown ones (0..), armor is in boxes, enemy_hp / enemy_attack multiply the campaign's own factor.
// Each pair is [first mission of the pack, last mission]; the game interpolates between them.
// weapon_drop is the highest level that drops, with an optional third number: how many levels below it still
// drop, the same in every mission (the game has one width per difficulty). Without it the campaign's width stays.
struct DropRange{double first,last;std::optional<double>width;};
struct DifficultyLimits{std::optional<DropRange>weapon_drop;std::optional<std::pair<double,double>>weapon_limit,armor_limit;std::optional<double>enemy_hp,enemy_attack;};
using ModeLimits=std::array<DifficultyLimits,5>;
struct PackText{std::string name,desc;};
struct Pack{std::map<std::string,PackText>localized;std::string id,name,root,description;int preferred=-1;int parity=-1;ModeConfig mode;std::string mode_template;LegacyImport legacy;std::optional<ModeLimits>limits;std::string limits_json;};
struct Dependency{std::string id,path,sha;bool required=true;};
struct EmbeddedPackage{std::string id,path;bool required=true;};
struct RuntimePlugin{std::string bundle_id,path,sha256;fs::path absolute;};
// A Bundle's own music bank (music/*.acb): Mod Platform loads it beside the game's music bank at start-up
// and answers Bgm() for cue names the game's bank does not have. logical is the path under Mods.
// "effect_banks" (effects/*.acb) are the same for PlaySe(): names the game's SEPRESET.SGO does not have.
// "voice_banks" (voices/*.awb, each with its <name>_LIST.AWE beside it) hold spoken lines: Mod Platform adds them to the
// game's own list of voice banks. The list file is a row of its own here, so its bytes count like the bank's.
// captions of a voice bank: line name -> language (JA EN KR CN SC) -> text. EN also serves a language without its own.
struct MusicBank{std::string bundle_id,path,sha256,logical;fs::path absolute;std::map<std::string,std::map<std::string,std::string>>captions;};
constexpr std::size_t kMaxVoiceCaptionBytes=2000;
constexpr std::size_t kMaxMusicBanksPerBundle=16;
constexpr std::uintmax_t kMaxMusicBankBytes=64ull*1024*1024;
// The DLL of a bundle differs from the checksum in its bundle.json. Interactive callers may ask the player and
// then call accept_plugin_hash; everybody else treats it as any other preparation error.
struct PluginHashMismatch:std::runtime_error{
    std::string bundle_id,bundle_name,path,pinned,actual;fs::path manifest,absolute;
    PluginHashMismatch(std::string id,std::string name,std::string rel,std::string pin,std::string now,fs::path json,fs::path dll):
        std::runtime_error("MissionBundle runtime plugin sha256 mismatch: "+rel),bundle_id(std::move(id)),bundle_name(std::move(name)),path(std::move(rel)),pinned(std::move(pin)),actual(std::move(now)),manifest(std::move(json)),absolute(std::move(dll)){}
};
struct Bundle{fs::path dir;std::string folder,id,name,version,override_rel;std::vector<Pack>packs;std::vector<Dependency>dependencies;std::vector<EmbeddedPackage>embedded_packages;std::vector<RuntimePlugin>runtime_plugins;std::vector<MusicBank>music_banks;};
struct Allocation{const Bundle*b{};const Pack*p{};int slot=-1;fs::path provider;bool authored=false;std::string view_rel,logical_key;Allocation()=default;Allocation(const Bundle*bb,const Pack*pp,int s,fs::path pr={},bool au=false,std::string vr={},std::string key={}):b(bb),p(pp),slot(s),provider(std::move(pr)),authored(au),view_rel(std::move(vr)),logical_key(std::move(key)){} };
struct LegacyLoosePack{int slot=-1;fs::path dir;std::string rel;std::vector<std::string>metadata_rel;};
struct FileRoute{int slot=-1;char scope='P';std::string tail;fs::path target;};
struct SemanticOverlay{std::string target,rel,sha256;fs::path path;};
struct ThumbnailClaim;
struct Result{std::string generation,bundle_set_sha256,active_map,provider_map,entitlement_policy,mode_list,registry_json;std::vector<Allocation>allocations;std::vector<LegacyLoosePack>legacy_loose;std::size_t hakken_loose{},metadata_hits{},metadata_misses{};std::vector<FileRoute>file_routes;std::vector<std::string>dependency_paths;std::vector<SemanticOverlay>semantic_overlays;std::vector<ThumbnailClaim>thumbnails;std::vector<RuntimePlugin>runtime_plugins;std::vector<MusicBank>music_banks;Array bundle_fingerprints,allocation_identities,session_content;};
inline constexpr std::string_view kVanillaParityTemplate="vanilla_by_parity";
inline constexpr std::string_view kEntitlementBaseOwned="BASE_OWNED";
inline constexpr std::string_view kEntitlementLegacyParity="LEGACY_PARITY";
inline bool has_mode_source(const Pack&p){return !p.mode.path.empty()||p.mode_template==kVanillaParityTemplate;}
inline bool uses_vanilla_parity_template(const Pack&p){return p.mode_template==kVanillaParityTemplate;}
inline std::string_view entitlement_policy_for_pack(const Pack&p) noexcept {
    // Only normal authored bundles using the base-owned semantic template are
    // entitlement-neutral. Explicit donor/import paths deliberately retain
    // historical MPPP odd/even DLC validation compatibility.
    return uses_vanilla_parity_template(p) && !p.legacy.enabled ? kEntitlementBaseOwned : kEntitlementLegacyParity;
}
inline int effective_mode_source(const Pack&p,int target_slot){
    (void)target_slot;
    if(!p.mode.path.empty())return p.mode.source;
    // Historical wire token retained for bundle compatibility.  Normal authored
    // bundles no longer inherit DLC1/DLC2 entitlement identity or resources: the
    // neutral template source is EDF6's base Scenario pair (logical source 0).
    if(uses_vanilla_parity_template(p))return 0;
    return -1;
}
inline std::string fold(std::string s){for(auto&c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
inline std::string path_utf8(const fs::path&p){auto u=p.generic_u8string();return {reinterpret_cast<const char*>(u.data()),u.size()};}
inline fs::path path_from_utf8(std::string_view s){std::u8string u;u.reserve(s.size());for(unsigned char c:s)u.push_back(static_cast<char8_t>(c));return fs::path(u);}
inline bool windows_reserved_segment(std::string_view q){if(q.empty()||q.back()=='.'||q.back()==' ')return true;for(unsigned char c:q)if(c<0x20||c==0x7f||c=='<'||c=='>'||c=='"'||c=='|'||c=='?'||c=='*')return true;auto dot=q.find('.');auto base=fold(std::string(q.substr(0,dot)));if(base=="con"||base=="prn"||base=="aux"||base=="nul"||base=="conin$"||base=="conout$")return true;if(base.size()==4&&(base.rfind("com",0)==0||base.rfind("lpt",0)==0)&&base[3]>='1'&&base[3]<='9')return true;return false;}
inline bool idok(std::string_view s){if(s.empty()||s.size()>64||!((s[0]>='a'&&s[0]<='z')||(s[0]>='0'&&s[0]<='9')))return false;for(char c:s)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))return false;return true;}
inline bool authored_mission_idok(std::string_view s){if(s.size()<2||s.size()>128)return false;const bool m=(s[0]=='M'||s[0]=='m');const bool dm=s.size()>=3&&(s[0]=='D'||s[0]=='d')&&(s[1]=='M'||s[1]=='m');if(!m&&!dm)return false;for(std::size_t i=1;i<s.size();++i){char c=s[i];if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))return false;}return true;}
inline std::string safe_rel(std::string s){std::replace(s.begin(),s.end(),'\\','/');if(s.empty()||s.front()=='/')throw std::runtime_error("empty/absolute MissionBundle relative path");std::size_t p=0;while(p<s.size()){auto e=s.find('/',p);if(e==std::string::npos)e=s.size();auto q=std::string_view(s).substr(p,e-p);if(q.empty()||q=="."||q==".."||q.find(':')!=std::string_view::npos||q.find('\0')!=std::string_view::npos||windows_reserved_segment(q))throw std::runtime_error("unsafe MissionBundle path: "+s);p=e+1;}return s;}
inline Value read_json(const fs::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("missing JSON: "+p.string());std::string s((std::istreambuf_iterator<char>(f)),{});if(s.size()>=3&&(unsigned char)s[0]==0xef&&(unsigned char)s[1]==0xbb&&(unsigned char)s[2]==0xbf)s.erase(0,3);return json::parse(s);}
inline constexpr std::array<std::string_view,5> kDifficulties={"EASY","NORMAL","HARD","HARDEST","INFERNO"};
inline ModeLimits parse_mode_limits(const Value&v,const std::string&where){
    const auto fail=[&](const std::string&s){return std::runtime_error("mode_limits "+s+": "+where);};
    if(!v.is_object())throw fail("must be an object");
    ModeLimits out;
    for(const auto&[difficulty,row]:v.object()){
        const auto at=std::find(kDifficulties.begin(),kDifficulties.end(),difficulty);
        if(at==kDifficulties.end())throw fail("difficulty unknown: "+difficulty);
        if(!row.is_object())throw fail(difficulty+" must be an object");
        auto&d=out[std::size_t(at-kDifficulties.begin())];
        const auto number=[&](const std::string&key,const Value&x,double lo,double hi,bool whole){
            if(!x.is_num()||!std::isfinite(x.num())||x.num()<lo||x.num()>hi||(whole&&x.num()!=std::floor(x.num())))throw fail(difficulty+"."+key+" out of range");
            return x.num();
        };
        const auto pair=[&](const std::string&key,const Value&x,double hi){
            if(!x.is_array()||x.array().size()!=2)throw fail(difficulty+"."+key+" must be [first mission, last mission]");
            return std::pair<double,double>{number(key,x.array()[0],0,hi,true),number(key,x.array()[1],0,hi,true)};
        };
        for(const auto&[key,x]:row.object()){
            if(key=="weapon_drop"){
                if(!x.is_array()||x.array().size()<2||x.array().size()>3)throw fail(difficulty+"."+key+" must be [highest in the first mission, highest in the last mission, levels below]");
                const auto&a=x.array();d.weapon_drop=DropRange{number(key,a[0],0,250,true),number(key,a[1],0,250,true),{}};
                if(a.size()==3)d.weapon_drop->width=number(key,a[2],0,250,true);
            }
            else if(key=="weapon_limit"||key=="armor_limit"){
                const auto q=pair(key,x,key=="weapon_limit"?250:1000000);
                if((q.first==0)!=(q.second==0))throw fail(difficulty+"."+key+" is [0, 0] for no limit, or two numbers from 1");
                (key=="weapon_limit"?d.weapon_limit:d.armor_limit)=q;
            }
            else if(key=="enemy_hp")d.enemy_hp=number(key,x,0.01,100,false);
            else if(key=="enemy_attack")d.enemy_attack=number(key,x,0.01,100,false);
            else throw fail(difficulty+" key unknown: "+key);
        }
    }
    return out;
}
// ModeList item 7 of a mode: per difficulty [level range], player factors, [drop low, high, spread],
// [hp, attack, other], ..., weapon limit knots, armor limit knots (the last two only online).
inline void apply_mode_limits(sgo::Node&row,bool online,const ModeLimits&limits){
    using T=sgo::Node::Type;
    const auto bad=[]{return std::runtime_error("base ModeList difficulty rows do not have the expected shape");};
    if(row.children.size()<8||row.children[7].type!=T::Ptr||row.children[7].children.size()!=limits.size())throw bad();
    const auto floats=[&](sgo::Node&n,std::size_t count)->std::vector<sgo::Node>&{
        if(n.type!=T::Ptr||n.children.size()<count)throw bad();
        for(std::size_t i=0;i<count;++i)if(n.children[i].type!=T::Float)throw bad();
        return n.children;
    };
    const auto knots=[&](sgo::Node&n,T type){
        if(n.type!=T::Ptr||n.children.empty()||n.children[0].type!=type)throw bad();
        n.children.resize(2,n.children[0]);return &n.children;
    };
    for(std::size_t i=0;i<limits.size();++i){
        const auto&d=limits[i];auto&item=row.children[7].children[i];
        if(item.type!=T::Ptr||item.children.size()<8)throw bad();
        if(d.weapon_drop){
            // The game (EDF.dll D7C40, D95C0) puts a middle m between low and high and drops the levels from m - spread
            // to m + margin, margin = max(0.05, (high - low) * 0.05). One shown level is 1/25 and covers its fractions
            // (92.5 shows as 92), so the top goes to almost the next level and the bottom to just under its own.
            const auto&w=*d.weapon_drop;auto&c=floats(item.children[2],3);
            const double margin=std::max(0.05,(w.last-w.first)/25*0.05);
            c[0].float_value=float((w.first+0.9)/25-margin);c[1].float_value=float((w.last+0.9)/25-margin);
            if(w.width)c[2].float_value=float(std::max(0.0,(*w.width+0.95)/25-margin));
        }
        if(d.enemy_hp)floats(item.children[3],2)[0].float_value*=float(*d.enemy_hp);
        if(d.enemy_attack)floats(item.children[3],2)[1].float_value*=float(*d.enemy_attack);
        if(!online)continue;
        if(d.weapon_limit){
            // The game shows trunc(value * 25); a negative knot is its own "no limit".
            const auto knot=[](double level){return level==0?-1.0f:float((level+0.5)/25);};
            auto&c=*knots(item.children[6],T::Float);c[0].float_value=knot(d.weapon_limit->first);c[1].float_value=knot(d.weapon_limit->second);
        }
        if(d.armor_limit){
            const auto knot=[](double boxes){return boxes==0?-1:std::int32_t(boxes);};
            auto&c=*knots(item.children[7],T::Int);c[0].int_value=knot(d.armor_limit->first);c[1].int_value=knot(d.armor_limit->second);
        }
    }
}
inline std::vector<std::uint8_t> read_bytes(const fs::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("missing file: "+p.string());return {std::istreambuf_iterator<char>(f),{}};}
inline std::string hexsha(const std::array<std::uint8_t,32>&h){static constexpr char d[]="0123456789abcdef";std::string o(64,'0');for(size_t i=0;i<32;++i){o[2*i]=d[h[i]>>4];o[2*i+1]=d[h[i]&15];}return o;}
inline std::string sha(std::string_view s){return hexsha(mppp::sha256tiny::bytes(s.data(),s.size()));}
inline std::string sha_bytes(const std::vector<std::uint8_t>&b){return hexsha(mppp::sha256tiny::bytes(b.data(),b.size()));}
inline std::string two(int s){return s<10?"0"+std::to_string(s):std::to_string(s);}
inline bool shaok(std::string_view s){if(s.size()!=64)return false;for(char c:s)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return false;return true;}
inline int manifest_slot(const Value&v,std::string_view where){if(!v.is_num())throw std::runtime_error("MissionBundle slot not numeric: "+std::string(where));const int s=json::exact_int(v.num(),where);if(s<3||s>99)throw std::runtime_error("MissionBundle slot must be integral 3..99: "+std::string(where));return s;}
inline bool linkish(const fs::path&p){if(fs::is_symlink(fs::symlink_status(p)))return true;
#ifdef _WIN32
const auto pw=p.wstring();const DWORD a=GetFileAttributesW(pw.c_str());if(a==INVALID_FILE_ATTRIBUTES)throw std::runtime_error("MissionBundle path attributes failed: "+p.string());if(a&FILE_ATTRIBUTE_REPARSE_POINT)return true;
#endif
return false;}
inline bool within(const fs::path&child,const fs::path&parent){std::error_code ec1,ec2;auto c=fs::weakly_canonical(child,ec1),p=fs::weakly_canonical(parent,ec2);if(ec1||ec2)return false;auto cf=fold(path_utf8(c)),pf=fold(path_utf8(p));while(pf.size()>1&&pf.back()=='/')pf.pop_back();return cf==pf||(cf.size()>pf.size()&&cf.compare(0,pf.size(),pf)==0&&cf[pf.size()]=='/');}
inline void validate_tree(const fs::path&root){if(linkish(root))throw std::runtime_error("MissionBundle link/junction/reparse root refused: "+root.string());for(auto it=fs::recursive_directory_iterator(root,fs::directory_options::none);it!=fs::recursive_directory_iterator();++it){if(linkish(it->path())){if(it->is_directory())it.disable_recursion_pending();throw std::runtime_error("MissionBundle link/junction/reparse entry refused: "+it->path().string());}if(!within(it->path(),root))throw std::runtime_error("MissionBundle tree escapes root: "+it->path().string());}}
using SourceHashes=snapshot::FileIndex;
inline std::string source_sha(const fs::path&path,const SourceHashes*index){
    return index?index->digest(path):snapshot::file_sha(path);
}
inline Object tree_manifest(const fs::path&root,const SourceHashes*index=nullptr){
    Object rows;
    if(!fs::exists(root))return rows;
    if(linkish(root))throw std::runtime_error("MissionBundle dependency link/junction refused: "+root.string());
    auto add=[&](const fs::path&p,std::string rel){
        Object r;r["bytes"]=double(fs::file_size(p));r["sha256"]=source_sha(p,index);
        rows[std::move(rel)]=std::move(r);
    };
    if(fs::is_regular_file(root)){add(root,path_utf8(root.filename()));return rows;}
    if(!fs::is_directory(root))throw std::runtime_error("MissionBundle dependency is neither file nor directory: "+root.string());
    // Object is an ordered map. Avoid canonicalizing both paths on every sort comparison.
    for(const auto&e:fs::recursive_directory_iterator(root)){
        if(linkish(e.path()))throw std::runtime_error("MissionBundle dependency link/junction refused: "+e.path().string());
        if(e.is_regular_file())add(e.path(),path_utf8(e.path().lexically_relative(root)));
    }
    return rows;
}
inline std::string tree_fingerprint(const fs::path&p){return sha(json::canonical(Value(tree_manifest(p))));}
inline Object legacy_loose_session_fingerprint_record(const LegacyLoosePack&p,const fs::path&mods){
    // A loose legacy pack has no authored stable ID.  Derive session identity
    // from its effective bytes, never from the local MissionPackNN number.
    Object eff;eff["format"]="edf6ml-session-content-v1";eff["pack_tree_sha256"]=tree_fingerprint(p.dir);std::vector<std::string> metaHashes;
    for(const auto&rel:p.metadata_rel){auto q=mods/path_from_utf8(rel);if(!fs::is_regular_file(q)||linkish(q)||!within(q,mods))throw std::runtime_error("legacy loose metadata missing/unsafe: "+rel);metaHashes.push_back(sha_bytes(read_bytes(q)));}
    std::sort(metaHashes.begin(),metaHashes.end());Array meta;for(auto&h:metaHashes)meta.emplace_back(h);eff["metadata_sha256"]=sha(json::canonical(Value(std::move(meta))));const auto content=sha(json::canonical(Value(eff)));Object row;row["logical_key"]="legacy.loose/"+content;row["active_content_sha256"]=content;row["scope"]="content-addressed legacy loose MissionPack tree + matching MISSION metadata bytes (physical paths excluded)";return row;
}
struct BundleFingerprint{Object row;std::string effective;};
inline BundleFingerprint bundle_fingerprint_record(const Bundle&b,const fs::path&mods,const SourceHashes*index=nullptr){
    auto manifest=tree_manifest(b.dir,index);auto local=sha(json::canonical(Value(manifest)));Object eff;eff["bundle_id"]=b.id;eff["version"]=b.version;eff["local_bundle_sha256"]=local;Array deps;
    for(const auto&d:b.dependencies){Object x;x["id"]=d.id;x["path"]=d.path;x["required"]=d.required;auto target=mods/path_from_utf8(d.path);if(!fs::exists(target)){if(d.required)throw std::runtime_error("required MissionBundle global dependency missing: "+d.id+" ("+d.path+")");x["status"]="MISSING";x["effective_sha256"]="";}else{auto got=tree_fingerprint(target);if(!d.sha.empty()&&got!=d.sha)throw std::runtime_error("MissionBundle global dependency hash mismatch: "+d.id);x["status"]="PASS";x["effective_sha256"]=got;}deps.push_back(Value(std::move(x)));}
    eff["global_dependencies"]=std::move(deps);auto effective=sha(json::canonical(Value(eff)));Object row;row["bundle_id"]=b.id;row["version"]=b.version;row["files"]=double(manifest.size());row["local_bundle_sha256"]=local;row["effective_content_sha256"]=effective;row["effective_scope"]="bundle tree + declared global dependency fingerprints";return {std::move(row),std::move(effective)};
}
inline std::string bundle_fingerprint(const Bundle&b,const fs::path&mods){return bundle_fingerprint_record(b,mods).effective;}
inline std::string session_escape_component(std::string_view s){
    static constexpr char h[]="0123456789ABCDEF";std::string o;
    for(unsigned char c:s){if((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-')o.push_back(char(c));else{o.push_back('%');o.push_back(h[c>>4]);o.push_back(h[c&15]);}}
    return o;
}
inline std::string authored_session_logical_key(const Bundle&b,const Pack&p){
    auto key=b.id+"@"+session_escape_component(b.version)+"/"+p.id;
    if(key.empty()||key.size()>127) throw std::runtime_error("MissionBundle session identity length invalid");
    for(unsigned char c:key){if(c<0x21||c>0x7e) throw std::runtime_error("MissionBundle session identity must be printable ASCII");}
    return key;
}
// Shared-assets can move physical bundle files to an immutable content store.
// Session identity must fingerprint their *logical bundle-relative paths* and
// verified contents, so promotion/GC topology cannot change multiplayer parity.
inline std::string selected_logical_tree_fingerprint(const Bundle&b,const fs::path&mods,std::string_view relroot,const SourceHashes*index=nullptr){
    const auto rootrel=safe_rel(std::string(relroot));
    const auto root=b.dir/path_from_utf8(rootrel);
    if(!fs::exists(root)||linkish(root)||!within(root,b.dir))
        throw std::runtime_error("MissionBundle selected logical tree root missing/unsafe: "+rootrel);
    Object files=tree_manifest(root,index);
    const auto mp=b.dir/".edf6ml-shared-assets.json";
    if(!fs::exists(mp))return sha(json::canonical(Value(files)));
    if(!fs::is_regular_file(mp)||linkish(mp)||!within(mp,b.dir))
        throw std::runtime_error("MissionBundle shared manifest unsafe: "+b.id);
    const auto manifest=read_json(mp);
    if(!manifest.is_object()||manifest.string_or("format")!="edf6ml-shared-assets-v1")
        throw std::runtime_error("MissionBundle shared manifest format mismatch");
    const auto*entries=manifest.get("entries");
    if(!entries||!entries->is_array())throw std::runtime_error("MissionBundle shared manifest entries invalid");
    std::set<std::string> folded;
    for(const auto&[rel,_]:files)folded.insert(fold(rel));
    const auto store=mods/".edf6ml"/"shared-assets";
    for(const auto&v:entries->array()){
        if(!v.is_object())throw std::runtime_error("MissionBundle shared entry invalid");
        const auto relative=safe_rel(v.string_or("path"));
        const auto lowered=fold(relative),rootkey=fold(rootrel);
        if(lowered.size()<=rootkey.size()||lowered.compare(0,rootkey.size(),rootkey)!=0||lowered[rootkey.size()]!='/')continue;
        const auto tail=relative.substr(rootkey.size()+1);
        if(tail.empty())throw std::runtime_error("MissionBundle shared entry empty tail");
        const auto h=fold(v.string_or("sha256"));
        const auto*size=v.get("bytes");
        if(!shaok(h)||!size||!size->is_num()||size->num()<0||size->num()>9007199254740991.0)
            throw std::runtime_error("MissionBundle shared entry digest/size invalid");
        const auto n=static_cast<std::uint64_t>(size->num());
        if(double(n)!=size->num())throw std::runtime_error("MissionBundle shared entry nonintegral byte count");
        const auto ext=fold(path_utf8(path_from_utf8(relative).extension()));
        if(ext.empty()||ext.size()>16||ext.front()!='.')throw std::runtime_error("MissionBundle shared extension invalid");
        const auto object="sha256/"+h.substr(0,2)+"/"+h+ext;
        if(v.string_or("object")!=object)throw std::runtime_error("MissionBundle shared object identity mismatch");
        const auto target=store/path_from_utf8(object);
        if(!fs::is_regular_file(target)||linkish(target)||!within(target,store)||fs::file_size(target)!=n)
            throw std::runtime_error("MissionBundle shared object missing/unsafe");
        if(source_sha(target,index)!=h)
            throw std::runtime_error("MissionBundle shared object content SHA mismatch");
        Object row;row["bytes"]=double(n);row["sha256"]=h;
        if(!folded.insert(fold(tail)).second){
            const auto it=files.find(tail);
            if(it==files.end()||json::canonical(Value(it->second))!=json::canonical(Value(row)))
                throw std::runtime_error("MissionBundle shared resource physical conflict: "+tail);
        }else files[tail]=std::move(row);
    }
    return sha(json::canonical(Value(files)));
}
// E6MS requires a slot-independent digest of the effective *selected pack*.
// Do not hash the allocation slot, generated paths or the enclosing bundle's
// unrelated sibling packs. A missing optional dependency is part of the digest.
inline Object pack_session_fingerprint_record(const Bundle&b,const Pack&p,const fs::path&mods,const SourceHashes*index=nullptr){
    const auto packroot=b.dir/path_from_utf8(p.root);
    if(!fs::is_directory(packroot)||linkish(packroot)||!within(packroot,b.dir))
        throw std::runtime_error("MissionBundle session pack root missing/unsafe: "+p.id);
    Object effective;
    effective["format"]="edf6ml-selected-mission-pack-content-v3";
    effective["bundle_id"]=b.id;
    effective["bundle_version"]=b.version;
    effective["pack_id"]=p.id;
    effective["pack_tree_sha256"]=selected_logical_tree_fingerprint(b,mods,p.root,index);
    // The tree pins the bytes. Bind the manifest's selectors as well so two
    // manifests cannot select different files or modes from the same tree.
    if(!p.mode.path.empty()){
        Object config;
        config["path"]=fold(p.mode.path);
        config["source_slot"]=double(p.mode.source);
        effective["mode_config"]=std::move(config);
    }
    if(!p.mode_template.empty())effective["mode_template"]=p.mode_template;
    if(p.limits)effective["mode_limits"]=p.limits_json;
    if(p.legacy.enabled){
        Object legacy;
        legacy["mission_root"]=fold(p.legacy.mission_root);
        Object variants;
        for(const auto&v:p.legacy.variants){
            Object variant;
            variant["list"]=fold(v.list);
            variant["image"]=fold(v.image);
            Object texts;
            for(const auto&[locale,rel]:v.txt)texts[locale]=fold(rel);
            variant["txt"]=std::move(texts);
            variants[v.mode]=std::move(variant);
        }
        legacy["variants"]=std::move(variants);
        effective["legacy_import"]=std::move(legacy);
    }
    if(!b.override_rel.empty()){
        const auto root=b.dir/path_from_utf8(b.override_rel);
        if(!fs::exists(root)||linkish(root)||!within(root,b.dir))
            throw std::runtime_error("MissionBundle shared override missing/unsafe: "+b.id);
        effective["bundle_override_sha256"]=selected_logical_tree_fingerprint(b,mods,b.override_rel,index);
    }
    Array embedded;
    for(const auto&ep:b.embedded_packages){
        const auto path=b.dir/path_from_utf8(ep.path);
        if(!fs::is_directory(path)||linkish(path)||!within(path,b.dir))
            throw std::runtime_error("MissionBundle embedded shared package missing/unsafe: "+ep.id);
        Object item;item["id"]=ep.id;item["required"]=ep.required;
        item["tree_sha256"]=selected_logical_tree_fingerprint(b,mods,ep.path,index);
        embedded.emplace_back(Value(std::move(item)));
    }
    effective["embedded_packages"]=std::move(embedded);
    Array pluginHashes;
    for(const auto&plugin:b.runtime_plugins){Object item;item["path"]=fold(plugin.path);item["sha256"]=plugin.sha256;pluginHashes.emplace_back(Value(std::move(item)));}
    effective["runtime_plugins"]=std::move(pluginHashes);
    if(!b.music_banks.empty()){Array bankHashes;for(const auto&bank:b.music_banks){Object item;item["path"]=fold(bank.path);item["sha256"]=bank.sha256;if(!bank.captions.empty()){Object lines;for(const auto&[line,texts]:bank.captions){Object t;for(const auto&[loc,text]:texts)t[loc]=text;lines[line]=Value(std::move(t));}item["captions"]=Value(std::move(lines));}bankHashes.emplace_back(Value(std::move(item)));}effective["music_banks"]=std::move(bankHashes);}
    Array deps;
    for(const auto&dep:b.dependencies){
        const auto path=mods/path_from_utf8(dep.path);
        Object item;item["id"]=dep.id;item["required"]=dep.required;
        if(!fs::exists(path)){
            if(dep.required)throw std::runtime_error("required MissionBundle session dependency missing: "+dep.id);
            item["state"]="MISSING";
        }else{
            if(linkish(path)||!within(path,mods))throw std::runtime_error("MissionBundle session dependency unsafe: "+dep.id);
            const auto digest=tree_fingerprint(path);
            if(!dep.sha.empty()&&fold(dep.sha)!=digest)throw std::runtime_error("MissionBundle session dependency changed: "+dep.id);
            item["state"]="PRESENT";item["tree_sha256"]=digest;
        }
        deps.emplace_back(Value(std::move(item)));
    }
    effective["global_dependencies"]=std::move(deps);
    const auto content=sha(json::canonical(Value(std::move(effective))));
    Object row;row["logical_key"]=authored_session_logical_key(b,p);
    row["active_content_sha256"]=content;row["declared_version"]=b.version;
    row["scope"]="v3: selected-pack tree and manifest selectors, shared overrides/embedded packages, runtime plugins and declared global dependencies (physical allocation independent)";
    return row;
}

// Writes the checksum the player accepted into bundle.json and leaves every other byte of the file alone.
// Refuses when the DLL or the manifest is no longer what the player was asked about.
inline void accept_plugin_hash(const PluginHashMismatch&m){
    if(linkish(m.manifest)||linkish(m.absolute))throw std::runtime_error("MissionBundle plugin update refused for a link: "+m.path);
    if(sha_bytes(read_bytes(m.absolute))!=m.actual)throw std::runtime_error("MissionBundle plugin changed again, start the game once more: "+m.path);
    const auto bytes=read_bytes(m.manifest);const std::string text(bytes.begin(),bytes.end());
    std::string lower=text;for(auto&c:lower)if(c>='A'&&c<='Z')c=char(c+32);
    auto pin=[&](std::string_view s)->std::string{if(s.substr(0,3)=="\xEF\xBB\xBF")s.remove_prefix(3);const auto d=json::parse(s);auto*rp=d.get("runtime_plugins");if(!rp||!rp->is_array())return {};for(const auto&row:rp->array())if(row.is_object()&&fold(safe_rel(row.string_or("path")))==fold(m.path))return fold(row.string_or("sha256"));return {};};
    if(pin(text)!=m.pinned)throw std::runtime_error("bundle.json changed, start the game once more: "+m.bundle_id);
    // Two plugins may share a checksum, so take the occurrence that changes this plugin's row.
    for(auto at=lower.find(m.pinned);at!=std::string::npos;at=lower.find(m.pinned,at+1)){
        auto next=text;next.replace(at,m.pinned.size(),m.actual);
        if(pin(next)==m.actual){atomicfile::write(m.manifest,next);return;}
    }
    throw std::runtime_error("cannot update the plugin checksum in bundle.json: "+m.bundle_id);
}
inline std::map<std::string,PackText> pack_localized(const Value&v,const std::string&id);
inline std::map<std::string,std::map<std::string,std::string>> voice_captions(const Value&row,const std::string&id);
inline std::vector<Bundle> discover(const fs::path&mods){std::vector<Bundle>out;auto root=mods/"MissionBundles";if(!fs::exists(root))return out;if(!fs::is_directory(root)||linkish(root)||!within(root,mods))throw std::runtime_error("MissionBundles root invalid/escaping Mods");std::set<std::string>ids;for(const auto&e:fs::directory_iterator(root)){if(!e.is_directory()||e.path().filename()=="_runtime")continue;auto mp=e.path()/"bundle.json";if(!fs::is_regular_file(mp))continue;if(linkish(e.path())||!within(e.path(),root))throw std::runtime_error("MissionBundle root link/junction/escape refused: "+e.path().string());validate_tree(e.path());auto d=read_json(mp);if(!d.is_object())throw std::runtime_error("bundle.json not object");auto fmt=d.string_or("format",std::string(kManifest));if(fmt!=kManifest&&fmt!="1")throw std::runtime_error("unsupported MissionBundle format");Bundle b;b.dir=fs::absolute(e.path());b.folder=path_utf8(e.path().filename());b.id=d.string_or("id");b.name=d.string_or("name");b.version=d.string_or("version","0");if(!idok(b.id)||b.name.empty()||b.version.empty())throw std::runtime_error("invalid MissionBundle identity: "+b.folder);if(!ids.insert(b.id).second)throw std::runtime_error("duplicate MissionBundle id: "+b.id);if(auto*x=d.get("override");x&&x->is_str())b.override_rel=safe_rel(x->str());else if(fs::is_directory(b.dir/"override"))b.override_rel="override";for(char c:b.folder){auto u=static_cast<unsigned char>(c);if(u<0x20||u==0x7f)throw std::runtime_error("control char in MissionBundle folder name");}if(auto*da=d.get("dependencies")){if(!da->is_array())throw std::runtime_error("MissionBundle dependencies not array: "+b.id);std::set<std::string>dids;for(auto&dv:da->array()){if(!dv.is_object())throw std::runtime_error("MissionBundle dependency not object: "+b.id);Dependency dep;dep.id=dv.string_or("id");if(!idok(dep.id)||!dids.insert(dep.id).second)throw std::runtime_error("invalid/duplicate MissionBundle dependency id: "+dep.id);if(dv.string_or("scope","global")!="global")throw std::runtime_error("unsupported MissionBundle dependency scope: "+dep.id);dep.path=safe_rel(dv.string_or("path"));dep.required=dv.bool_or("required",true);dep.sha=fold(dv.string_or("sha256"));if(!dep.sha.empty()&&!shaok(dep.sha))throw std::runtime_error("bad MissionBundle dependency SHA: "+dep.id);b.dependencies.push_back(std::move(dep));}}if(auto*ea=d.get("embedded_packages")){if(!ea->is_array())throw std::runtime_error("MissionBundle embedded_packages not array: "+b.id);std::set<std::string>eids,epaths;for(const auto&ev:ea->array()){if(!ev.is_object())throw std::runtime_error("MissionBundle embedded package not object: "+b.id);EmbeddedPackage ep;ep.id=ev.string_or("id");ep.path=safe_rel(ev.string_or("path"));ep.required=ev.bool_or("required",true);if(!idok(ep.id)||!eids.insert(ep.id).second)throw std::runtime_error("invalid/duplicate MissionBundle embedded package id: "+ep.id);if(!epaths.insert(fold(ep.path)).second)throw std::runtime_error("duplicate MissionBundle embedded package path: "+ep.path);if(!ep.required)throw std::runtime_error("optional MissionBundle embedded packages are not supported: "+ep.id);auto er=b.dir/path_from_utf8(ep.path);if(!fs::is_directory(er)||linkish(er)||!within(er,b.dir))throw std::runtime_error("MissionBundle embedded package root missing/unsafe: "+ep.path);auto em=er/"mod.json";if(!fs::is_regular_file(em)||linkish(em)||!within(em,er))throw std::runtime_error("MissionBundle embedded package mod.json missing/unsafe: "+ep.id);auto ed=read_json(em);if(!ed.is_object())throw std::runtime_error("MissionBundle embedded package manifest invalid: "+ep.id);auto mid=ed.string_or("id",ed.string_or("provider_id"));if(mid!=ep.id)throw std::runtime_error("MissionBundle embedded package id mismatch: "+ep.id);b.embedded_packages.push_back(std::move(ep));}}if(auto*rp=d.get("runtime_plugins")){
    if(!rp->is_array()||rp->array().size()>64)throw std::runtime_error("MissionBundle runtime_plugins must be array of <=64 DLLs: "+b.id);
    std::set<std::string> paths;
    for(const auto&row:rp->array()){
        if(!row.is_object())throw std::runtime_error("MissionBundle runtime_plugins entry not object: "+b.id);
        const auto rel=safe_rel(row.string_or("path"));
        const auto folded=fold(rel);
        if(folded.rfind("plugins/",0)!=0||folded.find('/',8)!=std::string::npos||folded.size()<13||folded.substr(folded.size()-4)!=".dll")
            throw std::runtime_error("MissionBundle runtime plugin must be direct plugins/*.dll: "+rel);
        if(!paths.insert(folded).second)throw std::runtime_error("duplicate MissionBundle runtime plugin path: "+rel);
        if(auto*required=row.get("required");required&&!required->is_bool())throw std::runtime_error("MissionBundle runtime plugin required must be boolean: "+rel);
        if(!row.bool_or("required",true))throw std::runtime_error("optional native MissionBundle plugins unsupported: "+rel);
        auto digest=fold(row.string_or("sha256"));
        if(!shaok(digest))throw std::runtime_error("MissionBundle runtime plugin requires pinned sha256: "+rel);
        const auto path=b.dir/path_from_utf8(rel);
        if(!fs::is_regular_file(path)||linkish(path)||!within(path,b.dir))
            throw std::runtime_error("MissionBundle runtime plugin missing/unsafe: "+rel);
        if(const auto actual=sha_bytes(read_bytes(path));actual!=digest)
            throw PluginHashMismatch(b.id,b.name,rel,digest,actual,fs::absolute(mp),fs::absolute(path));
        b.runtime_plugins.push_back({b.id,rel,digest,fs::absolute(path)});
    }
}
for(const std::string kind:{"music","effect","voice"})if(auto*mbk=d.get(kind+"_banks")){
    if(!mbk->is_array()||mbk->array().size()>kMaxMusicBanksPerBundle)throw std::runtime_error("MissionBundle "+kind+"_banks must be an array of at most 16 banks: "+b.id);
    const bool voice=kind=="voice";
    const std::string folder=kind=="music"?"music/":voice?"voices/":"effects/",ext=voice?".awb":".acb";
    std::set<std::string> banks;
    for(const auto&row:mbk->array()){
        if(!row.is_object())throw std::runtime_error("MissionBundle "+kind+"_banks entry not object: "+b.id);
        const auto rel=safe_rel(row.string_or("path"));
        const auto folded=fold(rel);
        const auto name=folded.size()>folder.size()?folded.substr(folder.size()):std::string();
        bool plain=!name.empty()&&name.size()<=64;
        for(char c:name)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'))plain=false;
        if(folded.rfind(folder,0)!=0||!plain||name.size()<5||name.substr(name.size()-4)!=ext)
            throw std::runtime_error("MissionBundle "+kind+" bank must be a direct "+folder+"*"+ext+" file with a plain name: "+rel);
        if(!banks.insert(folded).second)throw std::runtime_error("duplicate MissionBundle "+kind+" bank: "+rel);
        auto digest=fold(row.string_or("sha256"));
        if(!shaok(digest))throw std::runtime_error("MissionBundle "+kind+" bank requires pinned sha256: "+rel);
        const auto path=b.dir/path_from_utf8(rel);
        if(!fs::is_regular_file(path)||linkish(path)||!within(path,b.dir))throw std::runtime_error("MissionBundle "+kind+" bank missing/unsafe: "+rel);
        if(fs::file_size(path)>kMaxMusicBankBytes)throw std::runtime_error("MissionBundle "+kind+" bank larger than 64 MiB: "+rel);
        const auto bytes=read_bytes(path);
        if(voice){
            if(bytes.size()<32||bytes[0]!='A'||bytes[1]!='F'||bytes[2]!='S'||bytes[3]!='2')throw std::runtime_error("MissionBundle voice bank is not a CRI AWB (AFS2): "+rel);
            const auto listRel=rel.substr(0,rel.size()-4)+"_LIST.AWE";const auto listPath=b.dir/path_from_utf8(listRel);
            const auto listDigest=fold(row.string_or("list_sha256"));
            if(!shaok(listDigest))throw std::runtime_error("MissionBundle voice bank requires pinned list_sha256: "+rel);
            if(!fs::is_regular_file(listPath)||linkish(listPath)||!within(listPath,b.dir)||fs::file_size(listPath)>kMaxMusicBankBytes)throw std::runtime_error("MissionBundle voice list missing/unsafe: "+listRel);
            const auto list=read_bytes(listPath);
            if(list.size()<24||list[0]!='A'||list[1]!='W'||list[2]!='B'||list[3]!='E')throw std::runtime_error("MissionBundle voice list is not an AWE list (AWBE): "+listRel);
            if(sha_bytes(list)!=listDigest)throw std::runtime_error("MissionBundle voice list sha256 mismatch: "+listRel);
            b.music_banks.push_back({b.id,listRel,listDigest,"MissionBundles/"+b.folder+"/"+listRel,fs::absolute(listPath),{}});
        }else if(bytes.size()<32||bytes[0]!='@'||bytes[1]!='U'||bytes[2]!='T'||bytes[3]!='F')throw std::runtime_error("MissionBundle "+kind+" bank is not a CRI ACB (@UTF): "+rel);
        if(sha_bytes(bytes)!=digest)throw std::runtime_error("MissionBundle "+kind+" bank sha256 mismatch: "+rel);
        b.music_banks.push_back({b.id,rel,digest,"MissionBundles/"+b.folder+"/"+rel,fs::absolute(path),voice?voice_captions(row,b.id+"/"+rel):decltype(MusicBank::captions){}});
    }
}auto*pa=d.get("packs");if(!pa||!pa->is_array()||pa->array().empty())throw std::runtime_error("MissionBundle packs missing: "+b.id);std::set<std::string>pids;for(auto&v:pa->array()){if(!v.is_object())throw std::runtime_error("MissionBundle pack not object");Pack p;p.id=v.string_or("id");p.name=v.string_or("name",p.id);if(auto*de=v.get("description")){if(!de->is_str())throw std::runtime_error("MissionBundle pack description must be a string: "+b.id+"/"+p.id);p.description=de->str();}p.localized=pack_localized(v,b.id+"/"+p.id);p.root=safe_rel(v.string_or("root",p.id));if(!idok(p.id)||!pids.insert(p.id).second)throw std::runtime_error("invalid/duplicate pack id: "+p.id);if(auto*x=v.get("preferred_slot"))p.preferred=manifest_slot(*x,b.id+"/"+p.id+".preferred_slot");auto parity=v.string_or("slot_parity");if(parity=="odd")p.parity=1;else if(parity=="even")p.parity=0;else if(!parity.empty())throw std::runtime_error("bad slot parity");if(p.preferred!=-1&&(p.preferred<3||p.preferred>99))throw std::runtime_error("preferred slot OOB");if(p.preferred!=-1){int q=p.preferred&1;if(p.parity!=-1&&p.parity!=q)throw std::runtime_error("preferred/parity conflict");p.parity=q;}if(auto*m=v.get("mode_config")){if(!m->is_object())throw std::runtime_error("mode_config not object");p.mode.path=safe_rel(m->string_or("path"));auto*source=m->get("source_slot");if(!source)throw std::runtime_error("mode source slot missing");p.mode.source=manifest_slot(*source,b.id+"/"+p.id+".mode_config.source_slot");p.mode.sha=fold(m->string_or("sha256"));if(p.mode.source<3||p.mode.source>99)throw std::runtime_error("mode source slot OOB");int q=p.mode.source&1;if(p.parity!=-1&&p.parity!=q)throw std::runtime_error("mode source parity conflict");p.parity=q;}if(auto*mt=v.get("mode_template")){if(!mt->is_str())throw std::runtime_error("mode_template not string");p.mode_template=mt->str();if(p.mode_template!=kVanillaParityTemplate)throw std::runtime_error("unsupported mode_template: "+p.mode_template);if(!p.mode.path.empty())throw std::runtime_error("mode_template and mode_config are mutually exclusive");}if(auto*ml=v.get("mode_limits")){if(!uses_vanilla_parity_template(p)||v.get("legacy_import"))throw std::runtime_error("mode_limits needs mode_template "+std::string(kVanillaParityTemplate)+": "+b.id+"/"+p.id);p.limits=parse_mode_limits(*ml,b.id+"/"+p.id);p.limits_json=json::canonical(*ml);}if(auto*li=v.get("legacy_import")){if(!li->is_object())throw std::runtime_error("legacy_import not object");p.legacy.enabled=true;p.legacy.mission_root=safe_rel(li->string_or("mission_root"));auto*va=li->get("variants");if(!va||!va->is_array()||va->array().empty()||va->array().size()>2)throw std::runtime_error("legacy_import variants missing/invalid");std::set<std::string> modes;for(const auto&x:va->array()){if(!x.is_object())throw std::runtime_error("legacy_import variant not object");LegacyVariant lv;lv.mode=x.string_or("mode");for(auto&c:lv.mode)c=char(std::toupper(static_cast<unsigned char>(c)));if(lv.mode!="OFFLINE"&&lv.mode!="ONLINE")throw std::runtime_error("legacy_import mode invalid");if(!modes.insert(lv.mode).second)throw std::runtime_error("legacy_import duplicate mode");lv.list=safe_rel(x.string_or("list"));lv.image=safe_rel(x.string_or("image"));auto*ta=x.get("txt");if(!ta||!ta->is_array()||ta->array().empty())throw std::runtime_error("legacy_import TXT list missing");for(const auto&t:ta->array()){if(!t.is_object())throw std::runtime_error("legacy_import TXT row invalid");auto loc=t.string_or("locale");for(auto&c:loc)c=char(std::toupper(static_cast<unsigned char>(c)));if(loc.size()!=2||!lv.txt.emplace(loc,safe_rel(t.string_or("path"))).second)throw std::runtime_error("legacy_import TXT locale invalid/duplicate");}if(auto*disp=x.get("display")){if(!disp->is_object())throw std::runtime_error("legacy_import display not object");for(const auto&[lk,dv]:disp->object()){auto loc=lk;for(auto&c:loc)c=char(std::toupper(static_cast<unsigned char>(c)));if(loc.size()!=2||!dv.is_object())throw std::runtime_error("legacy_import display locale invalid");LegacyDisplay dd{dv.string_or("name"),dv.string_or("description")};if(dd.name.empty()||dd.desc.empty()||!lv.display.emplace(loc,std::move(dd)).second)throw std::runtime_error("legacy_import display missing/duplicate");}}p.legacy.variants.push_back(std::move(lv));}}auto pr=b.dir/path_from_utf8(p.root);if(!fs::is_directory(pr)||linkish(pr)||!within(pr,b.dir))throw std::runtime_error("pack root missing/unsafe: "+p.root);if(!p.legacy.enabled){auto missions=pr/"missions";if(!fs::is_directory(missions))throw std::runtime_error("missions root missing: "+p.root);for(auto&m:fs::directory_iterator(missions))if(m.is_directory()){auto n=path_utf8(m.path().filename());if(!authored_mission_idok(n))continue;if(!fs::is_regular_file(m.path()/"MISSION.AC")||!fs::is_regular_file(m.path()/"MISSION.RMPA"))throw std::runtime_error("mission payload missing: "+n);}}if(fs::is_regular_file(pr/"pack.json")){auto pd=read_json(pr/"pack.json");if(!pd.is_object())throw std::runtime_error("pack.json not object: "+p.id);auto declared=pd.string_or("id");if(!declared.empty()&&declared!=p.id)throw std::runtime_error("pack.json id mismatch: "+p.id);}if(!p.mode.path.empty()){auto mc=pr/path_from_utf8(p.mode.path);if(!fs::is_regular_file(mc))throw std::runtime_error("mode config missing");if(!p.mode.sha.empty()&&p.mode.sha!=sha_bytes(read_bytes(mc)))throw std::runtime_error("mode config SHA mismatch");}if(p.legacy.enabled){if(p.mode.path.empty())throw std::runtime_error("legacy_import requires mode_config");auto mr=pr/path_from_utf8(p.legacy.mission_root);if(!fs::is_directory(mr)||linkish(mr)||!within(mr,pr))throw std::runtime_error("legacy_import mission root missing/unsafe");for(const auto&lv:p.legacy.variants){for(const auto&rel:{lv.list,lv.image}){auto q=pr/path_from_utf8(rel);if(!fs::is_regular_file(q)||linkish(q)||!within(q,pr))throw std::runtime_error("legacy_import metadata missing/unsafe");}for(const auto&[_,rel]:lv.txt){auto q=pr/path_from_utf8(rel);if(!fs::is_regular_file(q)||linkish(q)||!within(q,pr))throw std::runtime_error("legacy_import TXT missing/unsafe");}}}b.packs.push_back(std::move(p));}out.push_back(std::move(b));}std::sort(out.begin(),out.end(),[](auto&a,auto&b){return a.id<b.id;});return out;}

inline std::vector<LegacyLoosePack> discover_legacy_loose(const fs::path&mods){
    std::vector<LegacyLoosePack> out;const auto root=mods/"MISSION";if(!fs::exists(root))return out;
    if(!fs::is_directory(root)||linkish(root)||!within(root,mods))throw std::runtime_error("legacy MISSION root invalid/escaping Mods");
    std::map<int,fs::path> slots;
    for(const auto&e:fs::directory_iterator(root)){
        if(!e.is_directory()) continue;
        const auto name=path_utf8(e.path().filename());
        const auto f=fold(name);
        if(f.size()!=13||f.rfind("missionpack",0)!=0||f[11]<'0'||f[11]>'9'||f[12]<'0'||f[12]>'9')continue;
        const int slot=(f[11]-'0')*10+(f[12]-'0');if(slot<3||slot>99)continue;
        if(!slots.emplace(slot,e.path()).second)throw std::runtime_error("duplicate/case-colliding legacy MissionPack slot: "+two(slot));
    }
    for(const auto&[slot,dir]:slots){
        if(linkish(dir)||!within(dir,root))throw std::runtime_error("legacy MissionPack root link/junction/escape refused: "+path_utf8(dir));
        validate_tree(dir);LegacyLoosePack p;p.slot=slot;p.dir=fs::absolute(dir);p.rel="MISSION/MissionPack"+two(slot);
        const auto prefix="missionlist_missionpack"+fold(two(slot))+".";
        for(const auto&e:fs::directory_iterator(root))if(e.is_regular_file()){
            const auto n=fold(path_utf8(e.path().filename()));if(n.rfind(prefix,0)==0)p.metadata_rel.push_back("MISSION/"+path_utf8(e.path().filename()));
        }
        std::sort(p.metadata_rel.begin(),p.metadata_rel.end(),[](const std::string&a,const std::string&b){return fold(a)<fold(b);});out.push_back(std::move(p));
    }
    return out;
}
inline void migrate_known_legacy_compat_rows(Object&reg,const std::vector<LegacyLoosePack>&legacy){
    auto&logical=reg["logical_packs"].object();std::set<int> slots;for(const auto&p:legacy)slots.insert(p.slot);
    for(auto it=logical.begin();it!=logical.end();){
        const auto key=it->first;const auto slash=key.find('/');bool erase=false;
        if(slash!=std::string::npos&&key.substr(0,slash)=="legacy-flat-runtime-smoke"&&it->second.is_object()){
            auto*sv=it->second.get("slot");if(sv&&sv->is_num()){const int s=json::exact_int(sv->num(),key+".slot");erase=slots.count(s)!=0;}
        }
        if(erase)it=logical.erase(it);else ++it;
    }
}

inline fs::path registry_path(const fs::path&mods){return mods/".edf6ml"/"state"/"MISSION_SLOT_REGISTRY.json";}
inline fs::path registry_backup_path(const fs::path&mods){return mods/".edf6ml"/"state"/"MISSION_SLOT_REGISTRY.backup.json";}
inline fs::path legacy_registry_path(const fs::path&mods){return mods/"MissionBundles"/"_runtime"/"SLOT_REGISTRY.json";}
inline fs::path legacy_registry_backup_path(const fs::path&mods){return mods/"MissionBundles"/"_runtime"/"SLOT_REGISTRY.backup.json";}
inline Object empty_registry(){Object r;r["format"]=std::string(kRegistry);r["version"]=1.0;Array reserved;reserved.emplace_back(0.0);reserved.emplace_back(1.0);reserved.emplace_back(2.0);r["reserved_slots"]=std::move(reserved);r["logical_packs"]=Object{};return r;}
inline int registry_slot(const Value&v,std::string_view where){if(!v.is_num())throw std::runtime_error("MissionBundle registry slot not numeric: "+std::string(where));const int s=json::exact_int(v.num(),where);if(s<3||s>99)throw std::runtime_error("MissionBundle registry slot must be integral 3..99: "+std::string(where));return s;}
inline void validate_slot(int s){if(s<3||s>99)throw std::runtime_error("MissionBundle registry slot OOB");}
inline Object validate_registry(Object o){
    if(o.find("format")==o.end()||!o["format"].is_str()||o["format"].str()!=kRegistry)throw std::runtime_error("unsupported MissionBundle slot registry format");
    if(auto it=o.find("version");it!=o.end()){if(!it->second.is_num()||json::exact_int(it->second.num(),"MissionBundle registry version")!=1)throw std::runtime_error("unsupported MissionBundle slot registry version");}
    auto it=o.find("logical_packs");if(it==o.end()){o["logical_packs"]=Object{};it=o.find("logical_packs");}if(!it->second.is_object())throw std::runtime_error("MissionBundle registry logical_packs not object");
    std::set<int> used{0,1,2};
    for(const auto&[key,v]:it->second.object()){if(!v.is_object())throw std::runtime_error("bad MissionBundle registry row: "+key);auto slash=key.find('/');if(slash==std::string::npos||!idok(key.substr(0,slash))||!idok(key.substr(slash+1)))throw std::runtime_error("bad MissionBundle registry identity: "+key);const auto bid=v.string_or("bundle_id",key.substr(0,slash)),pid=v.string_or("pack_id",key.substr(slash+1));if(bid!=key.substr(0,slash)||pid!=key.substr(slash+1))throw std::runtime_error("MissionBundle registry embedded identity mismatch: "+key);auto*slotv=v.get("slot");if(!slotv)throw std::runtime_error("MissionBundle registry slot missing: "+key);int slot=registry_slot(*slotv,key+".slot");if(!used.insert(slot).second)throw std::runtime_error("MissionBundle registry slot collision: "+std::to_string(slot));if(auto*r=v.get("retired_slots")){if(!r->is_array())throw std::runtime_error("MissionBundle registry retired_slots not array: "+key);std::set<int> local;for(const auto&x:r->array()){int q=registry_slot(x,key+".retired_slots");if(q==slot||!local.insert(q).second||!used.insert(q).second)throw std::runtime_error("MissionBundle retired slot collision: "+key);}}}
    Array reserved;reserved.emplace_back(0.0);reserved.emplace_back(1.0);reserved.emplace_back(2.0);o["reserved_slots"]=std::move(reserved);o["format"]=std::string(kRegistry);o["version"]=1.0;return o;
}
inline std::string registry_text(const fs::path&p){std::ifstream f(p,std::ios::binary);if(!f)throw std::runtime_error("cannot read MissionBundle registry: "+p.string());return std::string((std::istreambuf_iterator<char>(f)),{});}
inline Object parse_registry_text(std::string s,const fs::path&source){try{if(s.size()>=3&&(unsigned char)s[0]==0xef&&(unsigned char)s[1]==0xbb&&(unsigned char)s[2]==0xbf)s.erase(0,3);auto v=json::parse(s);if(!v.is_object())throw std::runtime_error("registry root not object");return validate_registry(v.object());}catch(const std::exception&e){throw std::runtime_error("invalid MissionBundle registry "+source.string()+": "+e.what());}}
inline void atomic_registry_file(const fs::path&p,std::string_view data){atomicfile::write(p,data);if(registry_text(p)!=data)throw std::runtime_error("MissionBundle registry post-publish verification failed");}
inline constexpr std::string_view kSlotHistory="edf6ml-slot-history-v1";
// The slot history is written early, also by a preparation that then fails. When that was the very first one, nothing was
// published and the history names no registry: there is no registry to lose, and the next start must not be refused.
inline bool history_of_failed_first_start(const fs::path&state,const fs::path&history){
    for(auto name:{"PACKAGE_SET.json","MOD_SET.json"})if(fs::exists(state/name))return false;
    const auto text=registry_text(history);return text.find(kSlotHistory)!=std::string::npos&&text.find("MISSION_SLOT_REGISTRY")==std::string::npos;
}
inline bool established_registry_evidence(const fs::path&mods){const auto state=mods/".edf6ml"/"state";for(auto name:{"SLOT_HISTORY.json","SLOT_HISTORY.backup.json"})if(fs::is_regular_file(state/name)&&!history_of_failed_first_start(state,state/name))return true;auto shadow=mods/".edf6ml"/"shadow";for(auto name:{"MISSION_ACTIVE_SLOT_MAP.tsv","MODE_CONFIG_LIST_V1.tsv","MISSION_SLOT_REGISTRY_NEXT.json"})if(fs::is_regular_file(shadow/name))return true;auto old=mods/"MissionBundles"/"_runtime";for(auto name:{"ACTIVE_SLOT_MAP.tsv","MODE_CONFIG_LIST_V1.tsv"})if(fs::is_regular_file(old/name))return true;return false;}
inline Object load_registry(const fs::path&mods){
    const auto primary=registry_path(mods),backup=registry_backup_path(mods);
    if(fs::exists(primary)){if(!fs::is_regular_file(primary))throw std::runtime_error("MissionBundle registry primary is not a file");return parse_registry_text(registry_text(primary),primary);}
    if(fs::exists(backup)){if(!fs::is_regular_file(backup))throw std::runtime_error("MissionBundle registry backup is not a file");auto raw=registry_text(backup);auto o=parse_registry_text(raw,backup);atomic_registry_file(primary,raw);return o;}
    const auto legacy=legacy_registry_path(mods),legacyBackup=legacy_registry_backup_path(mods);
    if(fs::exists(legacy)){if(!fs::is_regular_file(legacy))throw std::runtime_error("legacy MissionBundle registry primary is not a file");return parse_registry_text(registry_text(legacy),legacy);}
    if(fs::exists(legacyBackup)){if(!fs::is_regular_file(legacyBackup))throw std::runtime_error("legacy MissionBundle registry backup is not a file");return parse_registry_text(registry_text(legacyBackup),legacyBackup);}
    if(established_registry_evidence(mods))throw std::runtime_error("MissionBundle slot registry missing on established runtime; refusing fresh save-slot reallocation");
    return empty_registry();
}
inline std::vector<Allocation> allocate(const std::vector<Bundle>&bs,Object&reg,const std::set<int>&reserved={}){auto&logical=reg["logical_packs"].object();std::set<int>blocked{0,1,2};for(int s:reserved){validate_slot(s);blocked.insert(s);}std::map<std::string,int>existing;for(auto&[k,v]:logical){if(!v.is_object())throw std::runtime_error("bad MissionBundle registry row");auto*sv=v.get("slot");if(!sv)throw std::runtime_error("MissionBundle registry slot missing: "+k);int s=registry_slot(*sv,k+".slot");if(!blocked.insert(s).second)throw std::runtime_error("MissionBundle registry slot collision");existing[k]=s;if(auto*r=v.get("retired_slots");r&&r->is_array())for(auto&x:r->array()){int q=registry_slot(x,k+".retired_slots");if(!blocked.insert(q).second)throw std::runtime_error("MissionBundle retired slot collision");}}
 std::set<std::string>active;std::vector<Allocation>out;for(auto&b:bs)for(auto&p:b.packs){auto key=b.id+"/"+p.id;active.insert(key);int slot=-1;if(existing.count(key))slot=existing[key];else{if(p.preferred!=-1&&!blocked.count(p.preferred))slot=p.preferred;else for(int s=3;s<=99;++s)if(!blocked.count(s)&&(p.parity==-1||(s&1)==p.parity)){slot=s;break;}if(slot<0)throw std::runtime_error("no MissionPack slot available: "+key);blocked.insert(slot);}if(p.parity!=-1&&(slot&1)!=p.parity)throw std::runtime_error("stable MissionPack parity conflict: "+key);Object row;row["bundle_id"]=b.id;row["pack_id"]=p.id;row["slot"]=double(slot);row["slot_parity"]=(slot&1)?"odd":"even";row["active_last_plan"]=true;if(auto it=logical.find(key);it!=logical.end()&&it->second.is_object()){for(auto&[k2,v2]:it->second.object())if(k2=="retired_slots")row[k2]=v2;}logical[key]=std::move(row);out.push_back(Allocation{&b,&p,slot,{},false,{},key});}for(auto&[k,v]:logical)if(!active.count(k)&&v.is_object()){v.object()["active_last_plan"]=false;v.object()["tombstone"]=true;}return out;}
inline sgo::Node* root(sgo::Document&d,std::string_view name){for(auto&n:d.variables)if(n.name==name)return &n;return nullptr;}
inline bool replace_pack_string(std::string&s,int old,int neu){const auto a=two(old),b=two(neu);auto exact=[&](std::string_view pre,std::string_view suf){if(s.size()!=pre.size()+2+suf.size()||!s.starts_with(pre)||!s.ends_with(suf)||s.substr(pre.size(),2)!=a)return false;s.replace(pre.size(),2,b);return true;};return exact("GameMode_Offline_MissionPack","")||exact("GameMode_Online_MissionPack","")||exact("GameMode_Desc_Offline_MissionPack","")||exact("GameMode_Desc_Online_MissionPack","")||exact("MissionPack",".MST")||exact("app:/Mission/MISSIONLIST_MISSIONPACK",".OFFLINE.LIST.SGO")||exact("app:/Mission/MISSIONLIST_MISSIONPACK",".ONLINE.LIST.SGO")||exact("app:/Mission/MISSIONLIST_MISSIONPACK",".OFFLINE.TXT.%LOCALE%.SGO")||exact("app:/Mission/MISSIONLIST_MISSIONPACK",".ONLINE.TXT.%LOCALE%.SGO");}
inline void rebase_strings(sgo::Node&n,int old,int neu){if(n.type==sgo::Node::Type::String){replace_pack_string(n.string_value,old,neu);return;}if(n.type==sgo::Node::Type::Ptr)for(auto&c:n.children)rebase_strings(c,old,neu);}
inline std::set<int> flat_config_mission_slots(const fs::path&p){
    auto d=sgo::decode(read_bytes(p));auto*m=root(d,"ModeList");if(!m||m->type!=sgo::Node::Type::Ptr)throw std::runtime_error("flat DefaultPackage/CONFIG.SGO ModeList missing/invalid");
    std::set<int> out;
    for(const auto&row:m->children){
        if(row.type!=sgo::Node::Type::Ptr||row.children.size()<10||row.children[0].type!=sgo::Node::Type::String)continue;
        const auto&name=row.children[0].string_value;int slot=-1;
        for(auto pre:{std::string_view("GameMode_Offline_MissionPack"),std::string_view("GameMode_Online_MissionPack")}){
            if(name.size()==pre.size()+2&&name.compare(0,pre.size(),pre)==0&&name[pre.size()]>='0'&&name[pre.size()]<='9'&&name[pre.size()+1]>='0'&&name[pre.size()+1]<='9'){slot=(name[pre.size()]-'0')*10+(name[pre.size()+1]-'0');break;}
        }
        if(slot<3||slot>99)continue;
        if(row.children[9].type!=sgo::Node::Type::Int||row.children[9].int_value!=slot)throw std::runtime_error("flat DefaultPackage/CONFIG.SGO ModeList slot mismatch: MP"+two(slot));
        out.insert(slot);
    }
    return out;
}

inline fs::path slot_history_path(const fs::path&mods){return mods/".edf6ml"/"state"/"SLOT_HISTORY.json";}
inline fs::path slot_history_backup_path(const fs::path&mods){return mods/".edf6ml"/"state"/"SLOT_HISTORY.backup.json";}
inline Object empty_slot_history(){Object r;r["format"]=std::string(kSlotHistory);r["version"]=1.0;r["slots"]=Object{};return r;}
inline Object validate_slot_history(Object o){
    if(o.find("format")==o.end()||!o["format"].is_str()||o["format"].str()!=kSlotHistory)throw std::runtime_error("unsupported MissionBundle slot history format");
    if(auto it=o.find("version");it!=o.end()){if(!it->second.is_num()||json::exact_int(it->second.num(),"MissionBundle slot history version")!=1)throw std::runtime_error("unsupported MissionBundle slot history version");}
    auto it=o.find("slots");if(it==o.end()){o["slots"]=Object{};it=o.find("slots");}if(!it->second.is_object())throw std::runtime_error("MissionBundle slot history slots not object");
    for(const auto&[k,v]:it->second.object()){if(k.size()!=4||k.rfind("MP",0)!=0||k[2]<'0'||k[2]>'9'||k[3]<'0'||k[3]>'9')throw std::runtime_error("bad MissionBundle slot history key: "+k);int slot=(k[2]-'0')*10+(k[3]-'0');validate_slot(slot);if(!v.is_object())throw std::runtime_error("bad MissionBundle slot history row: "+k);if(auto*sv=v.get("slot");!sv||registry_slot(*sv,k+".slot")!=slot)throw std::runtime_error("MissionBundle slot history slot mismatch: "+k);if(v.string_or("status")!="HISTORICALLY_USED")throw std::runtime_error("MissionBundle slot history status invalid: "+k);if(v.bool_or("reusable",true))throw std::runtime_error("MissionBundle slot history reusable=true forbidden: "+k);auto owner=v.string_or("owner","UNKNOWN");if(owner!="UNKNOWN"){auto slash=owner.find('/');if(slash==std::string::npos||!idok(owner.substr(0,slash))||!idok(owner.substr(slash+1)))throw std::runtime_error("MissionBundle slot history owner invalid: "+k);}auto*ev=v.get("evidence");if(!ev||!ev->is_array())throw std::runtime_error("MissionBundle slot history evidence missing: "+k);}
    o["format"]=std::string(kSlotHistory);o["version"]=1.0;return o;
}
inline Object parse_slot_history_text(std::string s,const fs::path&source){try{if(s.size()>=3&&(unsigned char)s[0]==0xef&&(unsigned char)s[1]==0xbb&&(unsigned char)s[2]==0xbf)s.erase(0,3);auto v=json::parse(s);if(!v.is_object())throw std::runtime_error("slot history root not object");return validate_slot_history(v.object());}catch(const std::exception&e){throw std::runtime_error("invalid MissionBundle slot history "+source.string()+": "+e.what());}}
inline Object load_slot_history(const fs::path&mods){auto p=slot_history_path(mods),b=slot_history_backup_path(mods);if(fs::exists(p)){if(!fs::is_regular_file(p))throw std::runtime_error("MissionBundle slot history primary is not a file");return parse_slot_history_text(registry_text(p),p);}if(fs::exists(b)){if(!fs::is_regular_file(b))throw std::runtime_error("MissionBundle slot history backup is not a file");auto raw=registry_text(b);auto o=parse_slot_history_text(raw,b);atomic_registry_file(p,raw);return o;}return empty_slot_history();}
inline void commit_slot_history(const fs::path&mods,std::string_view data){(void)parse_slot_history_text(std::string(data),slot_history_path(mods));atomic_registry_file(slot_history_path(mods),data);atomic_registry_file(slot_history_backup_path(mods),data);if(registry_text(slot_history_path(mods))!=registry_text(slot_history_backup_path(mods)))throw std::runtime_error("MissionBundle slot history mirror mismatch");}
inline void history_note(Object&h,int slot,std::string owner,std::string evidence){
    validate_slot(slot);auto key="MP"+two(slot);auto&slots=h["slots"].object();Object row;if(auto it=slots.find(key);it!=slots.end()&&it->second.is_object())row=it->second.object();row["slot"]=double(slot);row["status"]="HISTORICALLY_USED";row["reusable"]=false;auto old=(row.find("owner")!=row.end()&&row["owner"].is_str())?row["owner"].str():std::string("UNKNOWN");if(old=="UNKNOWN"&&owner!="UNKNOWN")row["owner"]=owner;else if(old.empty())row["owner"]=owner;else if(owner!="UNKNOWN"&&old!=owner)row["owner"]="UNKNOWN";else row["owner"]=old.empty()?owner:old;Array ev;if(auto*x=row.find("evidence")!=row.end()?&row["evidence"]:nullptr;x&&x->is_array())ev=x->array();bool seen=false;for(const auto&v:ev)if(v.is_str()&&v.str()==evidence)seen=true;if(!seen)ev.emplace_back(evidence);std::sort(ev.begin(),ev.end(),[](const Value&a,const Value&b){return a.str()<b.str();});row["evidence"]=std::move(ev);slots[key]=std::move(row);
}
inline void scan_text_for_slot_tokens(std::string_view s,const std::string&evidence,Object&h){for(std::size_t i=0;i+13<=s.size();++i){if(s.compare(i,11,"MissionPack")!=0)continue;char a=s[i+11],b=s[i+12];if(a<'0'||a>'9'||b<'0'||b>'9')continue;int slot=(a-'0')*10+(b-'0');if(slot>=3&&slot<=99)history_note(h,slot,"UNKNOWN",evidence);}}
inline void scan_save_root(const fs::path&save,Object&h){if(!fs::is_directory(save))return;for(auto it=fs::recursive_directory_iterator(save);it!=fs::recursive_directory_iterator();++it)if(it->is_regular_file()){std::error_code ec;auto sz=fs::file_size(it->path(),ec);if(ec||sz>64ull*1024ull*1024ull)continue;auto b=read_bytes(it->path());std::string raw(reinterpret_cast<const char*>(b.data()),b.size());scan_text_for_slot_tokens(raw,"SAVE_DATA_ASCII",h);std::string u;u.reserve(raw.size()/2);for(std::size_t i=0;i+1<raw.size();i+=2)if(raw[i+1]=='\0')u.push_back(raw[i]);else u.push_back(' ');scan_text_for_slot_tokens(u,"SAVE_DATA_UTF16LE",h);}}
inline std::set<int> reconcile_slot_history(const fs::path&mods,const Object&reg,const std::vector<LegacyLoosePack>&loose){
    auto h=load_slot_history(mods);std::map<int,std::string> known;auto it=reg.find("logical_packs");if(it!=reg.end()&&it->second.is_object())for(const auto&[k,v]:it->second.object())if(v.is_object()){if(auto*sv=v.get("slot")){int s=registry_slot(*sv,k+".slot");known[s]=k;history_note(h,s,k,"MISSION_SLOT_REGISTRY");}if(auto*r=v.get("retired_slots");r&&r->is_array())for(const auto&x:r->array()){int s=registry_slot(x,k+".retired_slots");history_note(h,s,k,"MISSION_SLOT_REGISTRY_RETIRED");}}
    for(const auto&p:loose)history_note(h,p.slot,"UNKNOWN","LOOSE_MISSIONPACK_ROOT");
    auto cfg=mods/"DefaultPackage"/"CONFIG.SGO";if(fs::is_regular_file(cfg))try{for(int s:flat_config_mission_slots(cfg))history_note(h,s,known.count(s)?known[s]:"UNKNOWN","DEFAULTPACKAGE_CONFIG_MODELIST");}catch(const std::exception&){throw;}
    for(auto rel:{fs::path(".edf6ml/shadow/MISSION_ACTIVE_SLOT_MAP.tsv"),fs::path(".edf6ml/shadow/MODE_CONFIG_LIST_V1.tsv"),fs::path("MissionBundles/_runtime/ACTIVE_SLOT_MAP.tsv"),fs::path("MissionBundles/_runtime/MODE_CONFIG_LIST_V1.tsv")}){auto p=mods/rel;if(fs::is_regular_file(p)){auto raw=registry_text(p);scan_text_for_slot_tokens(raw,"STATE:"+path_utf8(rel),h);}}
#ifdef _WIN32
    if(const char*la=std::getenv("LOCALAPPDATA"))scan_save_root(fs::path(la)/"EarthDefenceForce6"/"SAVE_DATA",h);
#endif
    auto raw=json::canonical(Value(validate_slot_history(h)))+"\n";auto current=slot_history_path(mods);if(!fs::is_regular_file(current)||registry_text(current)!=raw)commit_slot_history(mods,raw);std::set<int> blocked;for(const auto&[k,v]:h["slots"].object()){int s=registry_slot(*v.get("slot"),k+".slot");if(v.string_or("owner","UNKNOWN")!="UNKNOWN")continue;bool historical=false;if(auto*ev=v.get("evidence");ev&&ev->is_array())for(const auto&e:ev->array())if(e.is_str()&&e.str()!="DEFAULTPACKAGE_CONFIG_MODELIST")historical=true;if(historical)blocked.insert(s);}return blocked;
}
inline std::string canonical_list_path(int target,std::string_view mode){return "app:/Mission/MISSIONLIST_MISSIONPACK"+two(target)+"."+std::string(mode)+".LIST.SGO";}
inline std::string canonical_txt_path(int target,std::string_view mode){return "app:/Mission/MISSIONLIST_MISSIONPACK"+two(target)+"."+std::string(mode)+".TXT.%LOCALE%.SGO";}
inline std::string canonical_image_path(int target,std::string_view mode){return "app:/Mission/MISSIONLIST_MISSIONPACK"+two(target)+"."+std::string(mode)+".IMAGE.RAB";}
inline std::vector<std::uint8_t> mode_config_bytes(const std::vector<std::uint8_t>&src,int source,int target,const LegacyImport*legacy=nullptr,bool vanillaTemplate=false,const ModeLimits*limits=nullptr){auto d=sgo::decode(src);static constexpr std::array<std::string_view,6> req={"ModeList","PackageName","SoldierInit","SoldierWeaponCategory","WeaponTable","WeaponText"};if(d.variables.size()!=req.size())throw std::runtime_error("mode CONFIG root count != 6");for(size_t i=0;i<req.size();++i)if(d.variables[i].name!=req[i])throw std::runtime_error("mode CONFIG root mismatch");auto&m=d.variables[0];if(m.type!=sgo::Node::Type::Ptr)throw std::runtime_error("ModeList root not ptr");std::set<std::string>want;if(legacy&&legacy->enabled)for(const auto&v:legacy->variants)want.insert(v.mode);std::vector<sgo::Node>sel;std::set<std::string>got;for(auto row:m.children){if(row.type!=sgo::Node::Type::Ptr||row.children.size()<10||row.children[0].type!=sgo::Node::Type::String)continue;const bool baseAuthored=vanillaTemplate&&source==0;auto off=baseAuthored?std::string("GameMode_Scenario"):"GameMode_Offline_MissionPack"+two(source);auto on=baseAuthored?std::string("GameMode_OnlineScenario"):"GameMode_Online_MissionPack"+two(source);std::string mode;if(row.children[0].string_value==off)mode="OFFLINE";else if(row.children[0].string_value==on)mode="ONLINE";else continue;if(legacy&&legacy->enabled&&!want.count(mode))continue;if(row.children[9].type!=sgo::Node::Type::Int)throw std::runtime_error("ModeList field9 not int");if(!baseAuthored&&row.children[9].int_value!=source)throw std::runtime_error("ModeList field9 mismatch");if(baseAuthored){if(row.children.size()<10||row.children[1].type!=sgo::Node::Type::String||row.children[5].type!=sgo::Node::Type::String||row.children[8].type!=sgo::Node::Type::Int)throw std::runtime_error("base ModeList identity fields invalid");const auto suffix=std::string(mode=="OFFLINE"?"Offline":"Online")+"_MissionPack"+two(target);row.children[0].string_value="GameMode_"+suffix;row.children[1].string_value="GameMode_Desc_"+suffix;/* else the mode shows the base campaign text */row.children[5].string_value="MissionPack"+two(target)+".MST";row.children[8].int_value=mode=="OFFLINE"?0:1;row.children[9].int_value=target;if(limits)apply_mode_limits(row,mode=="ONLINE",*limits);}else if(source!=target){rebase_strings(row,source,target);row.children[9].int_value=target;}if((legacy&&legacy->enabled)||vanillaTemplate){if(row.children.size()<7||row.children[6].type!=sgo::Node::Type::Ptr||row.children[6].children.size()<3)throw std::runtime_error("ModeList resource tuple invalid");auto&rr=row.children[6].children;for(size_t i=0;i<3;++i)if(rr[i].type!=sgo::Node::Type::String)throw std::runtime_error("ModeList resource path not string");rr[0].string_value=canonical_list_path(target,mode);rr[1].string_value=canonical_txt_path(target,mode);rr[2].string_value=canonical_image_path(target,mode);got.insert(mode);}sel.push_back(std::move(row));}if(legacy&&legacy->enabled){if(sel.size()!=legacy->variants.size()||got!=want)throw std::runtime_error("legacy_import mode CONFIG rows do not match declared variants");}else if(sel.size()!=2)throw std::runtime_error("mode CONFIG source pair not exactly two");m.children=std::move(sel);return sgo::encode(d);}
inline std::vector<std::uint8_t> mode_config(const fs::path&p,int source,int target,const LegacyImport*legacy=nullptr,bool vanillaTemplate=false){return mode_config_bytes(read_bytes(p),source,target,legacy,vanillaTemplate);}
inline json::Value* table(Value&v){auto*x=v.get("variables");if(!x||!x->is_array())return nullptr;for(auto&n:x->array())if(n.is_object()&&n.string_or("name")=="table"&&n.string_or("type")=="ptr"&&n.get("value")&&n.get("value")->is_array())return n.get("value");return nullptr;}
inline double num(Value&v){auto*x=v.get("value");if(!x||!x->is_num())throw std::runtime_error("mission metadata numeric node expected");return x->num();}
inline void setnum(Value&v,double x){auto*q=v.get("value");if(!q||!q->is_num())throw std::runtime_error("mission metadata numeric node expected");*q=Value(x);}
inline void setstr(Value&v,std::string x){if(v.string_or("type")!="string")throw std::runtime_error("mission metadata string node expected");auto*q=v.get("value");if(!q||!q->is_str())throw std::runtime_error("mission metadata string missing");*q=Value(std::move(x));}
// Optional per-mission display data (mission.json):
//   "localized": {"JA":{"title":"..","description":".."},"KR":{..},"CN":{..},"SC":{..},"EN":{..}}
//   "thumbnail": {"path":"THUMBNAIL.DDS","sha256":"..","width":440,"height":220}
// Missing locale fields fall back to the top-level title/description. A thumbnail gives the
// mission its own LIST field2 display key; the matching TEXTURE entry is added to the effective
// base MISSION/MISSIONLIST.{OFFLINE,ONLINE}.IMAGE.RAB at prepare time (the game reads mission
// thumbnails from those base archives, not from pack-named IMAGE.RAB files).
inline constexpr std::array<std::string_view,5> kMissionLocales={"EN","JA","KR","CN","SC"};
inline constexpr std::uintmax_t kMaxMissionThumbnailBytes=64u*1024u*1024u;
struct MissionText{std::string title,desc;};
struct AuthoredThumbnail{fs::path file;std::string sha256;int width{},height{};};
struct AuthoredMission{std::string id,title,desc;fs::path dir;std::map<std::string,MissionText>localized;std::optional<AuthoredThumbnail>thumbnail;};
struct ThumbnailClaim{std::string owner,key,entry,sha256;std::vector<std::uint8_t>dds;};
inline std::map<std::string,MissionText> authored_localized(const Value&md,const std::string&id){
    std::map<std::string,MissionText> out;const auto*l=md.get("localized");if(!l)return out;
    if(!l->is_object())throw std::runtime_error("authored mission localized must be an object: "+id);
    for(const auto&[loc,v]:l->object()){
        if(std::find(kMissionLocales.begin(),kMissionLocales.end(),loc)==kMissionLocales.end())throw std::runtime_error("authored mission localized locale unsupported: "+id+" "+loc);
        if(!v.is_object())throw std::runtime_error("authored mission localized entry must be an object: "+id+" "+loc);
        MissionText t;for(const auto&[k,x]:v.object()){if(k!="title"&&k!="description")throw std::runtime_error("authored mission localized key unsupported: "+id+" "+loc+"."+k);if(!x.is_str())throw std::runtime_error("authored mission localized value must be a string: "+id+" "+loc+"."+k);(k=="title"?t.title:t.desc)=x.str();}
        out.emplace(loc,std::move(t));
    }
    return out;
}
inline std::uint32_t dds_u32(const std::vector<std::uint8_t>&b,std::size_t p){return std::uint32_t(b[p])|(std::uint32_t(b[p+1])<<8)|(std::uint32_t(b[p+2])<<16)|(std::uint32_t(b[p+3])<<24);}
// Every mission-list image shipped with the game is DXT1 (440x220, with or without mips). The data
// after the header must be complete: a truncated DDS would make the game read past the entry.
inline void check_thumbnail_dxt1(const std::vector<std::uint8_t>&b,std::uint32_t w,std::uint32_t h,const std::string&id){
    if((dds_u32(b,80)&4u)==0||b[84]!='D'||b[85]!='X'||b[86]!='T'||b[87]!='1')throw std::runtime_error("authored mission thumbnail must be DXT1 (BC1) compressed: "+id);
    if((dds_u32(b,112)&0xfe00u)!=0)throw std::runtime_error("authored mission thumbnail must be a plain 2D texture: "+id);
    const auto mips=(dds_u32(b,8)&0x20000u)?std::max<std::uint32_t>(1,dds_u32(b,28)):1u;if(mips>15)throw std::runtime_error("authored mission thumbnail mip count invalid: "+id);
    std::uint64_t need=128;for(std::uint32_t i=0;i<mips;++i){need+=std::uint64_t(std::max<std::uint32_t>(1,(w+3)/4))*std::max<std::uint32_t>(1,(h+3)/4)*8u;w=std::max<std::uint32_t>(1,w/2);h=std::max<std::uint32_t>(1,h/2);}
    if(b.size()<need)throw std::runtime_error("authored mission thumbnail DDS data is truncated: "+id+" ("+std::to_string(b.size())+" of "+std::to_string(need)+" bytes)");
}
inline bool thumbnail_name_ok(std::string_view s){if(s.empty()||s.size()>64||s=="."||s=="..")return false;for(char c:s){if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))return false;}return s.size()>4&&fold(std::string(s.substr(s.size()-4)))==".dds";}
inline std::optional<AuthoredThumbnail> authored_thumbnail(const fs::path&dir,const Value&md,const std::string&id){
    const auto*t=md.get("thumbnail");if(!t)return std::nullopt;
    if(!t->is_object())throw std::runtime_error("authored mission thumbnail must be an object: "+id);
    const auto rel=t->string_or("path");if(!thumbnail_name_ok(rel))throw std::runtime_error("authored mission thumbnail path must be a plain .dds file name in the mission folder: "+id);
    const auto file=dir/path_from_utf8(rel);if(!fs::is_regular_file(file)||linkish(file)||!within(file,dir))throw std::runtime_error("authored mission thumbnail missing/unsafe: "+id);
    if(fs::file_size(file)>kMaxMissionThumbnailBytes)throw std::runtime_error("authored mission thumbnail too large: "+id);
    const auto bytes=read_bytes(file);const auto want=fold(t->string_or("sha256"));
    if(!shaok(want)||want!=sha_bytes(bytes))throw std::runtime_error("authored mission thumbnail hash mismatch: "+id);
    if(bytes.size()<128||bytes[0]!='D'||bytes[1]!='D'||bytes[2]!='S'||bytes[3]!=' '||dds_u32(bytes,4)!=124)throw std::runtime_error("authored mission thumbnail is not a raw DDS file: "+id);
    const auto h=dds_u32(bytes,12),w=dds_u32(bytes,16);if(w==0||h==0||w>16384||h>16384)throw std::runtime_error("authored mission thumbnail DDS dimensions invalid: "+id);
    for(auto [key,dim]:{std::pair<const char*,std::uint32_t>{"width",w},{"height",h}}){if(const auto*d=t->get(key)){if(!d->is_num()||json::exact_int(d->num(),"authored mission thumbnail size")!=int(dim))throw std::runtime_error("authored mission thumbnail "+std::string(key)+" does not match the DDS header: "+id);}}
    check_thumbnail_dxt1(bytes,w,h,id);
    return AuthoredThumbnail{file,want,int(w),int(h)};
}
inline Value read_mission_marker(const fs::path&dir,const std::string&id){try{return read_json(dir/"mission.json");}catch(const std::exception&e){throw std::runtime_error("authored mission.json unreadable: "+id+": "+e.what());}}
inline std::vector<AuthoredMission> authored(const fs::path&pack){
    auto mr=pack/"missions";if(!fs::is_directory(mr)||linkish(mr)||!within(mr,pack))throw std::runtime_error("authored missions root unsafe");
    std::set<std::string> markerDirs;for(auto&e:fs::directory_iterator(mr))if(e.is_directory()&&fs::is_regular_file(e.path()/"mission.json"))markerDirs.insert(fold(path_utf8(e.path().filename())));
    const auto packJson=pack/"pack.json";bool authoredSchema=false;if(fs::is_regular_file(packJson)){auto probe=read_json(packJson);authoredSchema=probe.is_object()&&probe.string_or("schema")=="EDF6_LOGICAL_MISSION_PACK_V1";}
    if(markerDirs.empty()){if(authoredSchema)throw std::runtime_error("authored pack declares schema but has no mission markers");return {};}
    auto pd=read_json(packJson);if(!pd.is_object()||pd.string_or("schema")!="EDF6_LOGICAL_MISSION_PACK_V1")throw std::runtime_error("authored pack schema mismatch");auto*a=pd.get("missions");if(!a||!a->is_array()||a->array().empty())throw std::runtime_error("authored pack mission list missing");
    std::vector<AuthoredMission>out;std::set<std::string>seen;int ord=0;for(auto&r:a->array()){++ord;if(!r.is_object())throw std::runtime_error("authored mission row bad");auto id=r.string_or("id");if(!authored_mission_idok(id)||!seen.insert(fold(id)).second)throw std::runtime_error("invalid/duplicate authored mission id: "+id);auto*rowOrd=r.get("ordinal");if(!rowOrd||!rowOrd->is_num()||json::exact_int(rowOrd->num(),"authored pack mission ordinal")!=ord)throw std::runtime_error("authored pack mission ordinal mismatch: "+id);auto dir=mr/path_from_utf8(id);if(!fs::is_directory(dir)||linkish(dir)||!within(dir,mr))throw std::runtime_error("authored mission directory missing/unsafe: "+id);auto md=read_mission_marker(dir,id);if(!md.is_object()||md.string_or("schema")!="EDF6_MISSION_BUNDLE_MISSION_V1"||md.string_or("id")!=id)throw std::runtime_error("authored mission marker mismatch");auto*markerOrd=md.get("ordinal");if(!markerOrd||!markerOrd->is_num()||json::exact_int(markerOrd->num(),"authored mission marker ordinal")!=ord)throw std::runtime_error("authored mission marker ordinal mismatch: "+id);if(!fs::is_regular_file(dir/"MISSION.AC")||!fs::is_regular_file(dir/"MISSION.RMPA"))throw std::runtime_error("authored mission payload missing");const bool beforeBvm=fs::is_regular_file(dir/"BEFORE.BVM"),beforeRmpa=fs::is_regular_file(dir/"BEFORE.RMPA");if(beforeBvm!=beforeRmpa)throw std::runtime_error("authored mission BEFORE payload pair incomplete: "+id);auto ac=fold(md.string_or("ac_sha256")),rp=fold(md.string_or("rmpa_sha256"));if(!shaok(ac)||!shaok(rp)||ac!=sha_bytes(read_bytes(dir/"MISSION.AC"))||rp!=sha_bytes(read_bytes(dir/"MISSION.RMPA")))throw std::runtime_error("authored mission payload hash mismatch: "+id);out.push_back({id,md.string_or("title",r.string_or("title",id)),md.string_or("description"),dir,authored_localized(md,id),authored_thumbnail(dir,md,id)});}
    for(const auto&x:markerDirs){if(!seen.count(x))throw std::runtime_error("stale authored mission directory not declared by pack.json: "+x);}
    return out;
}
// Stable per-mission LIST field2 display key. It does not depend on the runtime slot, so the
// key (and any game state the game keys by it) survives slot reallocation.
// Optional per-pack display data (bundle.json, packs[]):
//   "localized": {"JA":{"name":"..","description":".."},"KR":{..},"CN":{..},"SC":{..},"EN":{..}}
// Missing texts fall back to the pack's own name/description.
inline std::map<std::string,PackText> pack_localized(const Value&v,const std::string&id){
    std::map<std::string,PackText> out;const auto*l=v.get("localized");if(!l)return out;
    if(!l->is_object())throw std::runtime_error("pack localized must be an object: "+id);
    for(const auto&[loc,e]:l->object()){
        if(std::find(kMissionLocales.begin(),kMissionLocales.end(),loc)==kMissionLocales.end())throw std::runtime_error("pack localized locale unsupported: "+id+" "+loc);
        if(!e.is_object())throw std::runtime_error("pack localized entry must be an object: "+id+" "+loc);
        PackText t;for(const auto&[k,x]:e.object()){if(k!="name"&&k!="description")throw std::runtime_error("pack localized key unsupported: "+id+" "+loc+"."+k);if(!x.is_str())throw std::runtime_error("pack localized value must be a string: "+id+" "+loc+"."+k);(k=="name"?t.name:t.desc)=x.str();}
        out.emplace(loc,std::move(t));
    }
    return out;
}
inline std::map<std::string,std::map<std::string,std::string>> voice_captions(const Value&row,const std::string&id){
    std::map<std::string,std::map<std::string,std::string>> out;const auto*c=row.get("captions");if(!c)return out;
    if(!c->is_object())throw std::runtime_error("voice bank captions must be an object: "+id);
    for(const auto&[line,texts]:c->object()){
        bool plain=!line.empty()&&line.size()<=64;for(char k:line)if(!((k>='A'&&k<='Z')||(k>='a'&&k<='z')||(k>='0'&&k<='9')||k=='_'))plain=false;
        if(!plain)throw std::runtime_error("voice bank caption has a bad line name: "+id+" "+line);
        if(!texts.is_object()||!texts.get("EN"))throw std::runtime_error("voice bank caption must be an object with EN: "+id+" "+line);
        for(const auto&[loc,x]:texts.object()){
            if(std::find(kMissionLocales.begin(),kMissionLocales.end(),loc)==kMissionLocales.end())throw std::runtime_error("voice bank caption locale unsupported: "+id+" "+line+"."+loc);
            if(!x.is_str()||x.str().empty()||x.str().size()>kMaxVoiceCaptionBytes)throw std::runtime_error("voice bank caption must be a text of 1 to 2000 bytes: "+id+" "+line+"."+loc);
            for(unsigned char k:x.str())if(k<0x20)throw std::runtime_error("voice bank caption must be one line: "+id+" "+line+"."+loc);
            out[line][loc]=x.str();
        }
    }
    return out;
}
inline std::string thumbnail_display_key(const Bundle&b,const Pack&p,const std::string&missionId){return "EDF6ML/"+sha(b.id+"\n"+p.id).substr(0,12)+"_"+missionId;}
// Game rule for mission thumbnails: RAB entry name = field2 with '\' and '/' turned into '_', plus ".dds".
inline std::string thumbnail_entry_name(std::string key){for(auto&c:key)if(c=='/'||c=='\\')c='_';return key+".dds";}
inline std::vector<ThumbnailClaim> thumbnail_claims(const Bundle&b,const Pack&p,const std::vector<AuthoredMission>&ms){
    std::vector<ThumbnailClaim> out;for(const auto&m:ms)if(m.thumbnail){
        auto dds=read_bytes(m.thumbnail->file);const auto owner=b.id+"/"+p.id+"/"+m.id;if(sha_bytes(dds)!=m.thumbnail->sha256)throw std::runtime_error("authored mission thumbnail changed during prepare: "+owner);
        auto key=thumbnail_display_key(b,p,m.id);auto entry=thumbnail_entry_name(key);out.push_back({owner,std::move(key),std::move(entry),m.thumbnail->sha256,std::move(dds)});
    }
    return out;
}
// Valid literal-only CMPL stream: big-endian decoded size, then groups of up to 8 literal bytes
// each preceded by an all-literal flag byte.
inline std::vector<std::uint8_t> cmpl_literal(const std::vector<std::uint8_t>&raw){if(raw.size()>0xffffffffu)throw std::runtime_error("CMPL payload too large");std::vector<std::uint8_t> out={'C','M','P','L',std::uint8_t(raw.size()>>24),std::uint8_t(raw.size()>>16),std::uint8_t(raw.size()>>8),std::uint8_t(raw.size())};out.reserve(8+raw.size()+raw.size()/8+1);for(std::size_t o=0;o<raw.size();o+=8){const auto n=std::min<std::size_t>(8,raw.size()-o);out.push_back(std::uint8_t((1u<<n)-1u));out.insert(out.end(),raw.begin()+std::ptrdiff_t(o),raw.begin()+std::ptrdiff_t(o+n));}return out;}
inline std::vector<std::uint8_t> cmpl_literal_decode(const std::vector<std::uint8_t>&b){if(b.size()<8||b[0]!='C'||b[1]!='M'||b[2]!='P'||b[3]!='L')throw std::runtime_error("not a CMPL stream");const std::size_t n=(std::size_t(b[4])<<24)|(std::size_t(b[5])<<16)|(std::size_t(b[6])<<8)|std::size_t(b[7]);std::vector<std::uint8_t> out;out.reserve(n);std::size_t p=8;while(out.size()<n){if(p>=b.size())throw std::runtime_error("CMPL literal stream truncated");const auto flags=b[p++];for(int i=0;i<8&&out.size()<n;++i){if(!(flags&(1u<<i)))throw std::runtime_error("CMPL stream is not literal-only");if(p>=b.size())throw std::runtime_error("CMPL literal stream truncated");out.push_back(b[p++]);}}if(p!=b.size())throw std::runtime_error("CMPL literal stream has trailing bytes");return out;}
// Adds one TEXTURE entry per claim to a base mission-list IMAGE.RAB. Every existing entry and its
// order stay byte-identical; a claim may not reuse an existing entry name (case-insensitive).
inline std::vector<std::uint8_t> add_thumbnail_entries(const std::vector<std::uint8_t>&baseRab,const std::vector<ThumbnailClaim>&claims,std::string_view logical){
    auto a=rab::decode(baseRab);if(std::find(a.types.begin(),a.types.end(),"TEXTURE")==a.types.end())throw std::runtime_error("mission thumbnail base archive has no TEXTURE type: "+std::string(logical));
    std::map<std::string,std::string> names;for(const auto&e:a.entries)names.emplace(fold(e.name),"base archive");
    for(const auto&c:claims){
        if(!names.emplace(fold(c.entry),c.owner).second)throw std::runtime_error("mission thumbnail entry "+c.entry+" of "+c.owner+" collides with "+names.at(fold(c.entry))+" in "+std::string(logical));
        rab::Entry e;e.name=c.entry;e.type_name="TEXTURE";e.blob=cmpl_literal(c.dds);a.entries.push_back(std::move(e));
    }
    auto out=rab::encode(a,true);if(rab::encode(rab::decode(out),true)!=out)throw std::runtime_error("mission thumbnail RAB rebuild mismatch: "+std::string(logical));return out;
}
// Same checks as authored(), but the message also names the bundle folder and pack, so the player
// can tell which MissionBundle stops the preparation.
inline std::vector<AuthoredMission> authored_of(const Bundle&b,const Pack&p,const fs::path&packroot){try{return authored(packroot);}catch(const std::exception&e){throw std::runtime_error("MissionBundle "+b.folder+" / pack "+p.id+": "+e.what());}}
inline fs::path ci_file(const fs::path&root,std::string_view name){fs::path hit;if(!fs::is_directory(root))return {};for(auto&e:fs::directory_iterator(root))if(e.is_regular_file()&&fold(path_utf8(e.path().filename()))==fold(std::string(name))){if(!hit.empty())throw std::runtime_error("case collision in MISSION metadata");hit=e.path();}return hit;}
struct SharedRef{std::string rel;fs::path target;};
inline std::map<std::string,SharedRef> shared_refs(const fs::path&mods,const Bundle&b){
    std::map<std::string,SharedRef> out;
    const auto mp=b.dir/".edf6ml-shared-assets.json";
    if(!fs::is_regular_file(mp))return out;
    auto d=read_json(mp);
    if(!d.is_object()||d.string_or("format")!="edf6ml-shared-assets-v1")
        throw std::runtime_error("bad MissionBundle shared asset manifest: "+b.folder);
    auto*a=d.get("entries");
    if(!a||!a->is_array())throw std::runtime_error("MissionBundle shared asset manifest entries missing: "+b.folder);
    const auto store=fs::absolute(mods/".edf6ml"/"shared-assets");
    if(fs::exists(store)&&linkish(store))throw std::runtime_error("MissionBundle shared asset store reparse root refused");
    for(const auto&v:a->array()){
        if(!v.is_object())throw std::runtime_error("MissionBundle shared asset manifest entry bad");
        auto rel=safe_rel(v.string_or("path")),obj=safe_rel(v.string_or("object"));
        auto h=fold(v.string_or("sha256"));
        const auto*nv=v.get("bytes");
        if(!shaok(h)||!nv||!nv->is_num()||nv->num()<0||nv->num()>9007199254740991.0)
            throw std::runtime_error("MissionBundle shared asset manifest identity invalid: "+rel);
        const auto bytes=static_cast<std::uint64_t>(nv->num());
        if(double(bytes)!=nv->num())throw std::runtime_error("MissionBundle shared asset byte count non-integral: "+rel);
        auto ext=fold(path_utf8(path_from_utf8(rel).extension()));
        if(ext.empty()||ext.size()>16||ext.front()!='.')throw std::runtime_error("MissionBundle shared asset extension invalid: "+rel);
        for(std::size_t i=1;i<ext.size();++i){char c=ext[i];if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'))throw std::runtime_error("MissionBundle shared asset extension invalid: "+rel);}
        const auto expected="sha256/"+h.substr(0,2)+"/"+h+ext;
        if(obj!=expected)throw std::runtime_error("MissionBundle shared asset object identity mismatch: "+rel);
        auto target=fs::absolute(store/path_from_utf8(obj));
        std::error_code ec;
        if(!fs::is_regular_file(target,ec)||ec||linkish(target)||!within(target,store)||fs::file_size(target,ec)!=bytes||ec)
            throw std::runtime_error("MissionBundle shared asset object missing/unsafe/size mismatch: "+obj);
        auto key=fold(rel);
        if(!out.emplace(key,SharedRef{rel,target}).second)throw std::runtime_error("MissionBundle shared asset manifest path collision");
    }
    return out;
}
inline bool rel_under(std::string_view rel,std::string_view root,std::string& tail){auto a=fold(std::string(rel)),b=fold(std::string(root));if(a.size()<=b.size()||a.compare(0,b.size(),b)!=0||a[b.size()]!='/')return false;tail=std::string(rel.substr(b.size()+1));return !tail.empty();}
inline std::string route_key(int slot,char scope,std::string_view tail){return two(slot)+"|"+std::string(1,scope)+"|"+fold(std::string(tail));}
inline void put_route(std::map<std::string,FileRoute>&routes,int slot,char scope,std::string tail,fs::path target){tail=safe_rel(std::move(tail));target=fs::absolute(std::move(target));auto key=route_key(slot,scope,tail);auto it=routes.find(key);if(it!=routes.end()){if(it->second.target!=target)throw std::runtime_error("MissionBundle file-route collision");return;}routes.emplace(std::move(key),FileRoute{slot,scope,std::move(tail),std::move(target)});}
inline std::string hex_route(std::string_view s){static constexpr char d[]="0123456789abcdef";std::string o(s.size()*2,'0');for(size_t i=0;i<s.size();++i){auto c=static_cast<unsigned char>(s[i]);o[i*2]=d[c>>4];o[i*2+1]=d[c&15];}return o;}
inline std::string file_route_text(const std::vector<FileRoute>&routes){std::string o="EDF6ML_MISSION_FILE_ROUTE_V1\n#slot\tscope\ttail_hex\ttarget_hex\n";for(const auto&r:routes)o+=two(r.slot)+"\t"+std::string(1,r.scope)+"\t"+hex_route(r.tail)+"\t"+hex_route(path_utf8(r.target))+"\n";o+="EOF\n";return o;}
inline void add_shared_routes_for_root(std::map<std::string,FileRoute>&routes,int slot,char scope,std::string_view rootRel,const std::map<std::string,SharedRef>&shared){for(const auto&[_,e]:shared){std::string tail;if(rel_under(e.rel,rootRel,tail))put_route(routes,slot,scope,std::move(tail),e.target);}}
inline void route_override_tree(Allocation&a,const fs::path&over,std::string_view overRel,std::map<std::string,FileRoute>&routes,const std::map<std::string,SharedRef>&shared){
    if(fs::is_directory(over))for(auto it=fs::recursive_directory_iterator(over);it!=fs::recursive_directory_iterator();++it){if(linkish(it->path())||!within(it->path(),over))throw std::runtime_error("MissionBundle override link/junction/escape refused");if(!it->is_regular_file())continue;auto tail=safe_rel(path_utf8(fs::relative(it->path(),over)));put_route(routes,a.slot,'P',std::move(tail),it->path());}
    for(const auto&[_,e]:shared){std::string tail;if(!rel_under(e.rel,overRel,tail))continue;put_route(routes,a.slot,'P',std::move(tail),e.target);}
}
inline int donor(Array&rows){int fb=-1;for(size_t i=0;i<rows.size();++i){auto&row=rows[i];if(!row.is_object()||row.string_or("type")!="ptr")continue;auto*v=row.get("value");if(!v||!v->is_array()||v->array().size()<11)continue;auto&a=v->array();if(num(a[10])==8){if(fb<0)fb=int(i);if(num(a[6])==0&&num(a[7])==0)return int(i);}}if(fb>=0)return fb;throw std::runtime_error("no safe donor LIST row");}
inline bool legacy_mission_idok(std::string_view s){if(s.empty()||s.size()>128||s=="."||s=="..")return false;for(char c:s)if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='.'||c=='_'||c=='-'))return false;return true;}
inline std::string mission_id_from_path(std::string s){std::replace(s.begin(),s.end(),'\\','/');while(!s.empty()&&s.back()=='/')s.pop_back();auto p=s.find_last_of('/');auto id=p==std::string::npos?s:s.substr(p+1);if(!legacy_mission_idok(id))throw std::runtime_error("legacy_import mission id invalid: "+id);return id;}
inline fs::path ci_dir(const fs::path&root,std::string_view name){fs::path hit;if(!fs::is_directory(root))return {};for(auto&e:fs::directory_iterator(root))if(e.is_directory()&&fold(path_utf8(e.path().filename()))==fold(std::string(name))){if(!hit.empty())throw std::runtime_error("legacy_import case-colliding mission directory");hit=e.path();}return hit;}
inline void copy_tree_files(const fs::path&src,const fs::path&dst){if(!fs::is_directory(src)||linkish(src))throw std::runtime_error("legacy_import mission source unsafe");for(auto it=fs::recursive_directory_iterator(src);it!=fs::recursive_directory_iterator();++it){if(linkish(it->path())||!within(it->path(),src))throw std::runtime_error("legacy_import mission tree link/escape refused");if(!it->is_regular_file())continue;auto rel=fs::relative(it->path(),src);auto q=dst/rel;fs::create_directories(q.parent_path());fs::copy_file(it->path(),q,fs::copy_options::overwrite_existing);}}
inline void build_legacy_import_view(publish::Transaction&tx,Allocation&a,std::map<std::string,FileRoute>&routes,const std::map<std::string,SharedRef>&shared){const auto packroot=a.b->dir/path_from_utf8(a.p->root);const auto sourceMissions=packroot/path_from_utf8(a.p->legacy.mission_root);auto view="PackViews/MP"+two(a.slot)+"_"+a.b->id+"_"+a.p->id;a.view_rel=view;auto stage=tx.path(view);fs::create_directories(stage);std::set<std::string>copied;for(const auto&lv:a.p->legacy.variants){auto ld=dsgo::to_json(dsgo::decode(read_bytes(packroot/path_from_utf8(lv.list))));auto*tv=table(ld);if(!tv||tv->array().empty())throw std::runtime_error("legacy_import LIST table missing/empty");for(auto&row:tv->array()){if(!row.is_object()||row.string_or("type")!="ptr")throw std::runtime_error("legacy_import LIST row invalid");auto*rv=row.get("value");if(!rv||!rv->is_array()||rv->array().size()<11)throw std::runtime_error("legacy_import LIST row too short");auto&v=rv->array();if(v[1].string_or("type")!="string")throw std::runtime_error("legacy_import LIST mission path not string");auto id=mission_id_from_path(v[1].string_or("value"));setstr(v[1],"./Mods/.edf6ml/shadow/"+view+"/MISSION/MissionPack"+two(a.slot)+"/"+id);if(copied.insert(fold(id)).second){auto src=ci_dir(sourceMissions,id);if(src.empty())throw std::runtime_error("legacy_import mission directory not found: "+id);auto ac=ci_file(src,"MISSION.AC"),rp=ci_file(src,"MISSION.RMPA");if(ac.empty()||rp.empty())throw std::runtime_error("legacy_import mission payload missing: "+id);auto dst=stage/"MISSION"/("MissionPack"+two(a.slot))/path_from_utf8(id);copy_tree_files(src,dst);if(!fs::is_regular_file(dst/"MISSION.AC"))fs::copy_file(ac,dst/"MISSION.AC",fs::copy_options::overwrite_existing);if(!fs::is_regular_file(dst/"MISSION.RMPA"))fs::copy_file(rp,dst/"MISSION.RMPA",fs::copy_options::overwrite_existing);}}publish::write_file(stage/"MISSION"/("MISSIONLIST_MISSIONPACK"+two(a.slot)+"."+lv.mode+".LIST.SGO"),dsgo::encode(dsgo::from_json(ld)));for(const auto&[loc,rel]:lv.txt)publish::write_file(stage/"MISSION"/("MISSIONLIST_MISSIONPACK"+two(a.slot)+"."+lv.mode+".TXT."+loc+".SGO"),read_bytes(packroot/path_from_utf8(rel)));publish::write_file(stage/"MISSION"/("MISSIONLIST_MISSIONPACK"+two(a.slot)+"."+lv.mode+".IMAGE.RAB"),read_bytes(packroot/path_from_utf8(lv.image)));}auto over=packroot/"override";auto overRel=a.p->root+"/override";route_override_tree(a,over,overRel,routes,shared);a.provider=stage;}
inline std::string authored_template_stem(const Pack&p,int source){
    // Keep the historical manifest token, but source generic authored metadata
    // only from the base-game campaign.  This makes bundle preparation independent
    // of DLC1/DLC2 resource installation and entitlement.
    if(uses_vanilla_parity_template(p)){
        if(source==0)return "MISSIONLIST";
        throw std::runtime_error("vanilla_by_parity neutral source must be base Scenario");
    }
    return "MISSIONLIST_MISSIONPACK"+two(source);
}
inline std::vector<std::uint8_t> authored_template_resource(const fs::path&game,const fs::path&mods,const Pack&p,const std::string&name){
    if(uses_vanilla_parity_template(p))return vanilla::read_cached(game,mods,"MISSION/"+name);
    auto q=ci_file(mods/"MISSION",name);if(q.empty())throw std::runtime_error("donor mission metadata missing: "+name);return read_bytes(q);
}
// Cache only generated LIST/TXT/IMAGE files. Never trust cached paths or reuse
// payloads, routes, plugin decisions, slot allocations or session identities.
inline std::string metadata_key(const Allocation&a,const std::vector<AuthoredMission>&ms,
                                const std::string&archive){
    Array missions;
    for(const auto&m:ms){
        Object localized;
        for(const auto&[lang,text]:m.localized)localized[lang]=Array{text.title,text.desc};
        missions.emplace_back(Array{m.id,m.title,m.desc,Value(std::move(localized)),
                                    m.thumbnail?m.thumbnail->sha256:std::string{}});
    }
    return sha(json::canonical(Value(Array{"EDF6ML_PACK_METADATA_V1",archive,a.b->id,a.p->id,
                                           double(a.slot),a.p->mode_template,Value(std::move(missions))})));
}
inline std::vector<std::string> metadata_names(int slot){
    std::vector<std::string> names;
    for(auto mode:{"OFFLINE","ONLINE"}){
        auto prefix="MISSIONLIST_MISSIONPACK"+two(slot)+"."+mode+".";
        for(auto tail:{"LIST.SGO","TXT.EN.SGO","TXT.JA.SGO","TXT.KR.SGO",
                       "TXT.CN.SGO","TXT.SC.SGO","IMAGE.RAB"})
            names.push_back(prefix+tail);
    }
    return names;
}
inline std::string metadata_digest(const fs::path&dir,int slot){
    std::string hashes;
    for(const auto&name:metadata_names(slot))hashes+=snapshot::file_sha(dir/name);
    return sha(hashes);
}
inline bool reuse_metadata(const publish::Transaction&tx,const Allocation&a,const std::string&key){
    const auto live=tx.live/a.view_rel,src=live/"MISSION",dst=a.provider/"MISSION";
    const auto marker=live/"PACK_METADATA_V1";
    try{
        if(!fs::is_regular_file(marker)||linkish(tx.live)||linkish(live.parent_path())||
           linkish(live)||linkish(src)||linkish(marker)||fs::file_size(marker)!=130)return false;
        const auto bytes=read_bytes(marker);
        const std::string record(bytes.begin(),bytes.end());
        if(!record.starts_with(key+"\n"))return false;
        fs::create_directories(dst);
        for(const auto&name:metadata_names(a.slot)){
            if(!fs::is_regular_file(src/name)||linkish(src/name))return false;
            publish::stage_immutable(src/name,dst/name);
        }
        // Verify staged bytes even when the file system supports hard links.
        if(record!=key+"\n"+metadata_digest(dst,a.slot)+"\n")return false;
        publish::write_file(a.provider/"PACK_METADATA_V1",record);
        return true;
    }catch(const std::runtime_error&){return false;}
}
inline void build_pack_view(const fs::path&game,const fs::path&mods,publish::Transaction&tx,Allocation&a,const std::vector<AuthoredMission>&ms,std::map<std::string,FileRoute>&routes,const std::map<std::string,SharedRef>&shared,Result*stats=nullptr){
    int source=effective_mode_source(*a.p,a.slot);
    if(source<0)throw std::runtime_error("authored pack requires mode_config source_slot or mode_template");
    auto view="PackViews/MP"+two(a.slot)+"_"+a.b->id+"_"+a.p->id;
    a.view_rel=view;
    auto stage=tx.path(view);
    a.provider=stage;
    fs::create_directories(stage);
    // Loose mode_config donors can change independently of the archives.
    const auto key=uses_vanilla_parity_template(*a.p)?metadata_key(a,ms,vanilla::archive_identity(game)):std::string{};
    if(!key.empty()&&reuse_metadata(tx,a,key)){
        if(stats)++stats->metadata_hits;
    }else{
        if(stats)++stats->metadata_misses;
        // A failed copy/check may have left partial files in the new stage.
        if(fs::exists(stage/"MISSION"))publish::remove_tree(stage/"MISSION");
        for(auto mode:{"OFFLINE","ONLINE"}){auto stem=authored_template_stem(*a.p,source);auto ln=stem+"."+mode+".LIST.SGO";auto ld=dsgo::to_json(dsgo::decode(authored_template_resource(game,mods,*a.p,ln)));auto*tv=table(ld);if(!tv)throw std::runtime_error("donor LIST table missing");auto&rows=tv->array();const auto donorRowCount=rows.size();int di=donor(rows);Array nr;for(size_t i=0;i<ms.size();++i){auto row=rows[size_t(di)];auto*rv=row.get("value");auto&v=rv->array();setnum(v[0],double(i));setstr(v[1],"./Mods/.edf6ml/shadow/"+view+"/MISSION/MissionPack"+two(a.slot)+"/"+ms[i].id);if(ms[i].thumbnail)setstr(v[2],thumbnail_display_key(*a.b,*a.p,ms[i].id));auto*p3=v[3].get("value");if(!p3||!p3->is_array()||p3->array().size()!=1)throw std::runtime_error("LIST donor field3 bad");setnum(p3->array()[0],double(i+1));setnum(v[4],double(i));setnum(v[5],0);setnum(v[6],0);setnum(v[7],0);setnum(v[9],ms.size()<=1?0.0:double(i)/double(ms.size()-1));setnum(v[10],8);nr.push_back(std::move(row));}tv->array()=std::move(nr);publish::write_file(stage/"MISSION"/("MISSIONLIST_MISSIONPACK"+two(a.slot)+"."+mode+".LIST.SGO"),dsgo::encode(dsgo::from_json(ld)));for(auto loc:{"EN","JA","KR","CN","SC"}){auto tn=stem+"."+mode+".TXT."+loc+".SGO";auto td=sgo::to_json(sgo::decode(authored_template_resource(game,mods,*a.p,tn)));auto*tt=table(td);if(!tt||tt->array().size()!=donorRowCount)throw std::runtime_error("donor TXT table mismatch");Array tr;for(size_t i=0;i<ms.size();++i){auto row=tt->array()[size_t(di)];auto*rv=row.get("value");if(!rv||!rv->is_array()||rv->array().size()!=2)throw std::runtime_error("TXT donor row bad");const MissionText*lt=nullptr;if(auto it=ms[i].localized.find(loc);it!=ms[i].localized.end())lt=&it->second;setstr(rv->array()[0],lt&&!lt->title.empty()?lt->title:ms[i].title);setstr(rv->array()[1],lt&&!lt->desc.empty()?lt->desc:ms[i].desc);tr.push_back(std::move(row));}tt->array()=std::move(tr);publish::write_file(stage/"MISSION"/("MISSIONLIST_MISSIONPACK"+two(a.slot)+"."+mode+".TXT."+loc+".SGO"),sgo::encode(sgo::from_json(td)));}auto imageName=stem+"."+mode+".IMAGE.RAB";auto image=authored_template_resource(game,mods,*a.p,imageName);const auto claims=thumbnail_claims(*a.b,*a.p,ms);if(!claims.empty())image=add_thumbnail_entries(image,claims,imageName);publish::write_file(stage/"MISSION"/("MISSIONLIST_MISSIONPACK"+two(a.slot)+"."+mode+".IMAGE.RAB"),image);}
        if(!key.empty())publish::write_file(stage/"PACK_METADATA_V1",key+"\n"+metadata_digest(stage/"MISSION",a.slot)+"\n");
    }

 for(auto&m:ms){auto q=stage/"MISSION"/("MissionPack"+two(a.slot))/m.id;fs::create_directories(q);fs::copy_file(m.dir/"MISSION.AC",q/"MISSION.AC",fs::copy_options::overwrite_existing);fs::copy_file(m.dir/"MISSION.RMPA",q/"MISSION.RMPA",fs::copy_options::overwrite_existing);const bool beforeBvm=fs::is_regular_file(m.dir/"BEFORE.BVM"),beforeRmpa=fs::is_regular_file(m.dir/"BEFORE.RMPA");if(beforeBvm!=beforeRmpa)throw std::runtime_error("authored mission BEFORE payload pair incomplete while staging: "+m.id);if(beforeBvm){fs::copy_file(m.dir/"BEFORE.BVM",q/"BEFORE.BVM",fs::copy_options::overwrite_existing);fs::copy_file(m.dir/"BEFORE.RMPA",q/"BEFORE.RMPA",fs::copy_options::overwrite_existing);}}auto over=a.b->dir/path_from_utf8(a.p->root)/"override";auto overRel=a.p->root+"/override";route_override_tree(a,over,overRel,routes,shared);a.provider=stage;}
inline void build_pack_view(const fs::path&mods,publish::Transaction&tx,Allocation&a,const std::vector<AuthoredMission>&ms,std::map<std::string,FileRoute>&routes,const std::map<std::string,SharedRef>&shared){build_pack_view(mods.parent_path(),mods,tx,a,ms,routes,shared);}


inline Object display_string_node(std::string key,std::string value){Object n;n["name"]=std::move(key);n["type"]="string";n["value"]=std::move(value);return n;}
inline void display_add_record(Array&ops,const std::string&key,const std::string&value){Object op;op["op"]="add-record";op["path"]="/variables[@name="+json::canonical(Value(key))+"]";op["new"]=Value(display_string_node(key,value));ops.emplace_back(Value(std::move(op)));}
inline std::vector<SemanticOverlay> build_display_overlays(publish::Transaction&tx,const std::vector<Allocation>&allocs,std::string_view contentGen){
    // Every mode introduced by ModeConfigs needs matching TEXTTABLE keys.
    // R25K previously published labels only for legacy imports that explicitly
    // declared a localized display block. The native HUi mode picker then had
    // no names for authored MissionBundles and for missing locales.
    // Keep explicit legacy display labels authoritative and supply a stable
    // English fallback for the remaining required languages. The pack's own "description" (bundle.json)
    // is the mode description in every language without its own "localized" text; without one the text names the bundle and the pack.
    std::map<std::string,Array> byLocale;
    constexpr std::array<std::string_view,5> locales={"EN","JA","KR","CN","SC"};
    for(const auto&a:allocs){
        if(!a.b||!a.p||!has_mode_source(*a.p))continue;
        const auto& pack=*a.p;
        std::vector<std::string> modes;
        if(pack.legacy.enabled){for(const auto&variant:pack.legacy.variants)modes.push_back(variant.mode);}
        else modes={"OFFLINE","ONLINE"};
        for(const auto&mode:modes){
            const auto title=mode=="OFFLINE"?"Offline":"Online";
            const auto nameKey=std::string("GameMode_")+title+"_MissionPack"+two(a.slot);
            const auto descKey=std::string("GameMode_Desc_")+title+"_MissionPack"+two(a.slot);
            const auto fallbackName=(pack.name.empty()?a.b->name:pack.name)+" ("+title+")";
            const auto fallbackDesc=!pack.description.empty()?pack.description:(a.b->name.empty()?a.b->id:a.b->name)+" / "+pack.id+" ("+title+")";
            for(const auto loc:locales){
                std::string name=fallbackName,desc=fallbackDesc;
                if(pack.legacy.enabled){
                    for(const auto&variant:pack.legacy.variants){
                        if(variant.mode!=mode)continue;
                        auto hit=variant.display.find(std::string(loc));
                        if(hit!=variant.display.end()){name=hit->second.name;desc=hit->second.desc;}
                        break;
                    }
                }
                if(auto t=pack.localized.find(std::string(loc));t!=pack.localized.end()){
                    if(!t->second.name.empty())name=t->second.name+" ("+title+")";
                    if(!t->second.desc.empty())desc=t->second.desc;
                }
                auto&ops=byLocale[std::string(loc)];
                display_add_record(ops,nameKey,name);
                display_add_record(ops,descKey,desc);
            }
        }
    }
    std::vector<SemanticOverlay> out;
    for(auto&[loc,ops]:byLocale){
        Object patch;patch["format"]="edf6ml-sgo-semantic-patch-v1";
        auto target="etc/TEXTTABLE_STEAM."+loc+".TXT_SGO";
        patch["target"]=target;patch["operations"]=Value(std::move(ops));
        const auto text=json::canonical(Value(std::move(patch)))+"\n";
        const auto rel="MissionBundles/_runtime/SemanticPatches/"+std::string(contentGen)+"/TEXTTABLE_STEAM."+loc+".patch.json";
        const auto path=tx.path(rel);publish::write_file(path,text);
        out.push_back({target,rel,sha(text),path});
    }
    return out;
}

// Emit a single atomic ModeList overlay onto the CONFIG actually parsed by EDF.
// Loading multiple tiny CONFIG.SGOs at later callbacks returned success but did
// not prove that HUiRoom's enumerated ModeList contained the new rows.
inline SemanticOverlay build_mode_composite(publish::Transaction&tx,const Array&rows,std::string_view contentGen){
    if(rows.empty())throw std::runtime_error("empty composite ModeList");
    Array ops;
    for(const auto&row:rows){Object op;op["op"]="ensure-mode-row";
        op["path"]="/variables[@name=\"ModeList\"]/value";
        op["new"]=row;ops.emplace_back(Value(std::move(op)));}
    Object patch;patch["format"]="edf6ml-sgo-semantic-patch-v1";
    patch["target"]="DefaultPackage/CONFIG.SGO";
    patch["operations"]=Value(std::move(ops));
    auto txt=json::canonical(Value(std::move(patch)))+"\n";
    auto rel="MissionBundles/_runtime/SemanticPatches/"+std::string(contentGen)+"/CONFIG_MODELIST.patch.json";
    auto path=tx.path(rel);publish::write_file(path,txt);
    return {"DefaultPackage/CONFIG.SGO",rel,sha(txt),path};
}


struct HakkenAllocatedPack{const hakken::ModePack*pack{};int slot=-1;std::string mst;std::vector<Value>rows;std::vector<std::string>deps;std::string content_sha;};
inline fs::path find_ci_file(const fs::path&dir,std::string_view wanted){if(!fs::is_directory(dir))return {};auto w=fold(std::string(wanted));for(const auto&e:fs::directory_iterator(dir))if(e.is_regular_file()&&fold(path_utf8(e.path().filename()))==w)return e.path();return {};}
inline std::vector<std::uint8_t> effective_baseline_bytes(const fs::path&game,const fs::path&mods,std::string_view logical){auto rel=safe_rel(std::string(logical));auto q=mods/path_from_utf8(rel);if(fs::is_regular_file(q)){if(linkish(q)||!within(q,mods))throw std::runtime_error("HAKKEN compatibility loose baseline unsafe: "+rel);return read_bytes(q);}return vanilla::read_cached(game,mods,logical);}
inline std::set<int> registry_occupied_slots(const Object&reg){std::set<int>out{0,1,2};auto it=reg.find("logical_packs");if(it==reg.end()||!it->second.is_object())return out;for(const auto&[key,v]:it->second.object())if(v.is_object()){if(auto*s=v.get("slot"))out.insert(registry_slot(*s,key+".slot"));if(auto*r=v.get("retired_slots");r&&r->is_array())for(const auto&x:r->array())out.insert(registry_slot(x,key+".retired_slots"));}return out;}
inline bool mode_name_exists(const Value&config,std::string_view name){auto*m=hakken::root_named(config,"ModeList");if(!m)return false;for(const auto&r:hakken::ptr_array(*m,"ModeList")){const auto&v=hakken::ptr_array(r,"ModeList row");if(!v.empty()&&v[0].is_object()&&v[0].string_or("type")=="string"&&hakken::node_string(v[0],"ModeList name")==name)return true;}return false;}
inline SemanticOverlay build_hakken_mode_overlay(publish::Transaction&tx,const Array&rows,const Value&baseline,std::string_view contentGen){Array ops;for(const auto&row:rows){const auto&v=hakken::ptr_array(row,"HAKKEN ModeList row");if(v.size()<10)throw std::runtime_error("HAKKEN ModeList row too short");auto name=hakken::node_string(v[0],"HAKKEN ModeList name");Object op;if(mode_name_exists(baseline,name)){op["op"]="set";op["path"]="/variables[@name=\"ModeList\"]/value[value.0.value="+json::canonical(Value(name))+"]";op["new"]=row;}else{op["op"]="ensure-mode-row";op["path"]="/variables[@name=\"ModeList\"]/value";op["new"]=row;}ops.emplace_back(Value(std::move(op)));}Object patch;patch["format"]="edf6ml-sgo-semantic-patch-v1";patch["target"]="DefaultPackage/CONFIG.SGO";patch["operations"]=Value(std::move(ops));auto txt=json::canonical(Value(std::move(patch)))+"\n";auto rel="MissionBundles/_runtime/SemanticPatches/"+std::string(contentGen)+"/HAKKEN_CONFIG_MODELIST.patch.json";auto path=tx.path(rel);publish::write_file(path,txt);return {"DefaultPackage/CONFIG.SGO",rel,sha(txt),path};}
inline std::vector<SemanticOverlay> build_hakken_text_overlays(const fs::path&game,const fs::path&mods,publish::Transaction&tx,const std::vector<HakkenAllocatedPack>&packs,std::string_view contentGen){std::vector<SemanticOverlay>out;for(auto loc:{std::string("CN"),std::string("EN"),std::string("JA"),std::string("KR"),std::string("SC")}){std::map<std::string,std::string>claims;for(const auto&a:packs)for(const auto&v:a.pack->variants)if(auto*t=hakken::mode_text_for(v,loc))for(const auto&[k,val]:*t){auto[it,ins]=claims.emplace(k,val);if(!ins&&it->second!=val)throw std::runtime_error("HAKKEN ModeTextRef conflict for "+loc+" key "+k);}if(claims.empty())continue;auto logical="ETC/TEXTTABLE_STEAM."+loc+".TXT_SGO";auto base=codec::decode(effective_baseline_bytes(game,mods,logical));if(base.kind!=codec::Kind::SGO)throw std::runtime_error("HAKKEN text baseline is not SGO: "+logical);std::set<std::string>existing;if(auto*vars=base.value.get("variables");vars&&vars->is_array())for(const auto&n:vars->array())if(n.is_object()&&!n.string_or("name").empty())existing.insert(n.string_or("name"));Array ops;for(const auto&[k,val]:claims){Object node;node["name"]=k;node["type"]="string";node["value"]=val;Object op;if(existing.count(k)){op["op"]="set";op["path"]="/variables[@name="+json::canonical(Value(k))+"]";}else{op["op"]="add-record";op["path"]="/variables[@name="+json::canonical(Value(k))+"]";}op["new"]=Value(std::move(node));ops.emplace_back(Value(std::move(op)));}Object patch;patch["format"]="edf6ml-sgo-semantic-patch-v1";patch["target"]=logical;patch["operations"]=Value(std::move(ops));auto txt=json::canonical(Value(std::move(patch)))+"\n";auto rel="MissionBundles/_runtime/SemanticPatches/"+std::string(contentGen)+"/HAKKEN_TEXT_"+loc+".patch.json";auto path=tx.path(rel);publish::write_file(path,txt);out.push_back({logical,rel,sha(txt),path});}return out;}
inline std::vector<HakkenAllocatedPack> prepare_hakken_modes(const fs::path&game,const fs::path&mods,Object&reg,const std::vector<hakken::ModePack>&packs){std::vector<HakkenAllocatedPack>out;if(packs.empty())return out;auto missionRoot=hakken::child_dir_ci(mods,"MISSION");if(!fs::is_directory(missionRoot))throw std::runtime_error("HAKKEN mission compatibility source directory disappeared");auto canonical=codec::decode(vanilla::read_cached(game,mods,"DefaultPackage/CONFIG.SGO"));if(canonical.kind!=codec::Kind::SGO)throw std::runtime_error("canonical CONFIG is not SGO for HAKKEN compatibility");auto ledger=hakken::mission_ledger(mods);auto occupied=registry_occupied_slots(reg);auto&logical=reg["logical_packs"].object();for(const auto&pack:packs){HakkenAllocatedPack a;a.pack=&pack;std::vector<Value>typed;typed.reserve(pack.variants.size());int embeddedSlot=-1;std::string embeddedMst;for(const auto&v:pack.variants){auto row=hakken::typed_mode_row(v.raw,canonical.value,v.online,pack.id);auto&f=hakken::ptr_array(row,pack.id+" ModeListRef");if(f.size()<11)throw std::runtime_error(pack.id+": ModeListRef has fewer than 11 fields");int s=hakken::node_int(f[9],pack.id+" ModeListRef[9]");auto mst=hakken::node_string(f[5],pack.id+" ModeListRef[5]");if(embeddedSlot<0)embeddedSlot=s;else if(s!=embeddedSlot)embeddedSlot=-2;if(embeddedMst.empty())embeddedMst=mst;else if(mst!=embeddedMst)embeddedMst.clear();typed.push_back(std::move(row));}
        const auto key="hakken-import/"+pack.pack_id;int slot=-1;std::string mst;auto existing=logical.find(key);if(existing!=logical.end()){if(!existing->second.is_object())throw std::runtime_error("bad HAKKEN migration registry row: "+key);slot=registry_slot(*existing->second.get("slot"),key+".slot");mst=existing->second.string_or("hakken_mst");occupied.insert(slot);}else{auto li=ledger.find(fold(pack.id));if(li!=ledger.end()){slot=li->second.number;mst=li->second.mst;if(occupied.count(slot))throw std::runtime_error("HAKKEN pack ledger slot "+std::to_string(slot)+" for "+pack.id+" collides with an existing MissionBundle/legacy allocation");}else if(embeddedSlot>=3&&embeddedSlot<=99&&!occupied.count(embeddedSlot))slot=embeddedSlot;else{for(int q=3;q<=99;++q)if(!occupied.count(q)){slot=q;break;}if(slot<0)throw std::runtime_error("no MissionPack slot available for HAKKEN pack: "+pack.id);}occupied.insert(slot);}if(mst.empty())mst=!embeddedMst.empty()?embeddedMst:pack.id+".MST";Object rr;rr["bundle_id"]="hakken-import";rr["pack_id"]=pack.pack_id;rr["slot"]=double(slot);rr["slot_parity"]=(slot&1)?"odd":"even";rr["active_last_plan"]=true;rr["hakken_id"]=pack.id;rr["hakken_mst"]=mst;if(existing!=logical.end()&&existing->second.is_object())if(auto*r=existing->second.get("retired_slots"))rr["retired_slots"]=*r;logical[key]=std::move(rr);a.slot=slot;a.mst=mst;
        std::string content="HAKKEN_MODE_PACK_V1\n"+pack.id+"\n";for(std::size_t i=0;i<pack.variants.size();++i){const auto&v=pack.variants[i];auto row=std::move(typed[i]);auto&f=hakken::ptr_array(row,pack.id+" ModeListRef");hakken::set_node_string(f[5],mst,pack.id+" ModeListRef[5]");auto&paths=hakken::ptr_array(f[6],pack.id+" ModeListRef[6]");if(paths.size()<3)throw std::runtime_error(pack.id+": ModeListRef field 6 needs list/text/image children");auto filename=path_utf8(v.file.filename());hakken::set_node_string(paths[0],"app:/Mission/"+filename,pack.id+" ModeListRef[6][0]");auto modeLc=v.online?"online":"offline";auto txtName=pack.id+"."+modeLc+".txt.EN.sgo";auto txt=find_ci_file(missionRoot,txtName);if(!txt.empty()){hakken::set_node_string(paths[1],"app:/Mission/"+pack.id+"."+modeLc+".txt.%LOCALE%.sgo",pack.id+" ModeListRef[6][1]");a.deps.push_back("MISSION/"+path_utf8(txt.filename()));content+=package::sha_file(txt);}auto imgName=pack.id+"."+modeLc+".image.rab";auto img=find_ci_file(missionRoot,imgName);if(!img.empty()){hakken::set_node_string(paths[2],"app:/Mission/"+path_utf8(img.filename()),pack.id+" ModeListRef[6][2]");a.deps.push_back("MISSION/"+path_utf8(img.filename()));content+=package::sha_file(img);}hakken::set_node_int(f[8],v.online?1:0,pack.id+" ModeListRef[8]");hakken::set_node_int(f[9],slot,pack.id+" ModeListRef[9]");hakken::set_node_int(f[10],v.online?1:0,pack.id+" ModeListRef[10]");a.rows.push_back(std::move(row));a.deps.push_back(v.rel);content+=v.sha;}std::sort(a.deps.begin(),a.deps.end());a.deps.erase(std::unique(a.deps.begin(),a.deps.end()),a.deps.end());a.content_sha=sha(content);out.push_back(std::move(a));}return out;}

inline Result prepare(const fs::path&mods,publish::Transaction&tx,const SourceHashes*index=nullptr,
                      std::optional<std::vector<Bundle>> discovered=std::nullopt){
    const auto game=mods.parent_path();
    Result r;auto bs=discovered?std::move(*discovered):discover(mods);auto hakkenPacks=hakken::discover_modes(mods);r.legacy_loose=discover_legacy_loose(mods);auto reg=load_registry(mods);migrate_known_legacy_compat_rows(reg,r.legacy_loose);
    std::set<int> legacySlots;for(const auto&p:r.legacy_loose)legacySlots.insert(p.slot);auto historicalSlots=reconcile_slot_history(mods,reg,r.legacy_loose);legacySlots.insert(historicalSlots.begin(),historicalSlots.end());r.allocations=allocate(bs,reg,legacySlots);auto hakkenAllocated=prepare_hakken_modes(game,mods,reg,hakkenPacks);r.hakken_loose=hakkenAllocated.size();
    std::string identity=json::canonical(Value(reg));std::set<std::string> depPaths;Array activeBundles;
    for(auto&b:bs){for(const auto&plugin:b.runtime_plugins)r.runtime_plugins.push_back(plugin);for(const auto&bank:b.music_banks)r.music_banks.push_back(bank);auto fp=bundle_fingerprint_record(b,mods,index);identity+=b.id+"@"+b.version+"="+fp.effective;r.bundle_fingerprints.emplace_back(Value(fp.row));Object brief;brief["id"]=b.id;brief["version"]=b.version;brief["effective"]=fp.effective;activeBundles.emplace_back(Value(std::move(brief)));for(const auto&d:b.dependencies)depPaths.insert(d.path);}
    if(!r.legacy_loose.empty()){
        std::string legacyIdentity="legacy.loose";Object fp;fp["bundle_id"]="legacy.loose";fp["version"]="direct-v1";fp["files"]=0.0;
        for(const auto&p:r.legacy_loose){auto sc=legacy_loose_session_fingerprint_record(p,mods);legacyIdentity+=";"+two(p.slot)+"="+sc.at("active_content_sha256").str();depPaths.insert(p.rel);for(const auto&m:p.metadata_rel)depPaths.insert(m);Object ai;ai["logical_key"]="legacy.loose/mp"+two(p.slot);ai["physical_slot"]=double(p.slot);r.allocation_identities.emplace_back(Value(std::move(ai)));sc["physical_slot"]=double(p.slot);r.session_content.emplace_back(Value(std::move(sc)));}
        const auto eff=sha(legacyIdentity);fp["local_bundle_sha256"]=eff;fp["effective_content_sha256"]=eff;fp["effective_scope"]="legacy loose MissionPack trees + matching MISSION metadata bytes";r.bundle_fingerprints.emplace_back(Value(fp));Object brief;brief["id"]="legacy.loose";brief["version"]="direct-v1";brief["effective"]=eff;activeBundles.emplace_back(Value(std::move(brief)));identity+=legacyIdentity;
    }
    if(!hakkenAllocated.empty()){
        std::string hidentity="hakken-import";Object fp;fp["bundle_id"]="hakken-import";fp["version"]="ewc-empc-v1";fp["files"]=double(hakkenAllocated.size());
        for(const auto&a:hakkenAllocated){hidentity+=";"+a.pack->pack_id+"="+a.content_sha;for(const auto&d:a.deps)depPaths.insert(d);Object ai;ai["logical_key"]="hakken-import/"+a.pack->pack_id;ai["physical_slot"]=double(a.slot);r.allocation_identities.emplace_back(Value(std::move(ai)));Object sc;sc["logical_key"]="hakken-import/"+a.pack->pack_id;sc["active_content_sha256"]=a.content_sha;sc["scope"]="HAKKEN ModeListRef/ModeTextRef loose mission inputs";sc["physical_slot"]=double(a.slot);r.session_content.emplace_back(Value(std::move(sc)));}
        const auto eff=sha(hidentity);fp["local_bundle_sha256"]=eff;fp["effective_content_sha256"]=eff;fp["effective_scope"]="HAKKEN loose mission list refs + companion metadata";r.bundle_fingerprints.emplace_back(Value(fp));Object brief;brief["id"]="hakken-import";brief["version"]="ewc-empc-v1";brief["effective"]=eff;activeBundles.emplace_back(Value(std::move(brief)));identity+=hidentity;
    }
    r.dependency_paths.assign(depPaths.begin(),depPaths.end());
    for(auto&a:r.allocations){identity+=a.b->id+"/"+a.p->id+":"+std::to_string(a.slot);Object ai;ai["logical_key"]=a.b->id+"/"+a.p->id;ai["physical_slot"]=double(a.slot);r.allocation_identities.emplace_back(Value(std::move(ai)));auto sc=pack_session_fingerprint_record(*a.b,*a.p,mods,index);sc["physical_slot"]=double(a.slot);r.session_content.emplace_back(Value(std::move(sc)));}
    Object bundleSet;bundleSet["bundles"]=std::move(activeBundles);Array allocSorted=r.allocation_identities;std::sort(allocSorted.begin(),allocSorted.end(),[](const Value&a,const Value&b){return a.string_or("logical_key")<b.string_or("logical_key");});Array allocForHash;for(const auto&v:allocSorted){Object x;x["logical_key"]=v.string_or("logical_key");x["slot"]=v.num_or("physical_slot",-1);allocForHash.emplace_back(Value(std::move(x)));}bundleSet["allocations"]=std::move(allocForHash);r.bundle_set_sha256=sha(json::canonical(Value(std::move(bundleSet))));r.generation=sha(identity).substr(0,32);
    r.active_map="#slot\tbundle_folder\tpack_root\tbundle_id\tpack_id\n#generation\t"+r.generation+"\n";r.provider_map="EDF6ML_MISSION_PROVIDER_MAP_V1\n#slot\tpack_root\tbundle_root\n";r.entitlement_policy="EDF6ML_MISSION_ENTITLEMENT_POLICY_V1\n#generation\t"+r.generation+"\n#slot\tpolicy\n";
    for(const auto&p:r.legacy_loose){r.active_map+=two(p.slot)+"\tMISSION\tMissionPack"+two(p.slot)+"\tlegacy.loose\tmp"+two(p.slot)+"\n";r.provider_map+=two(p.slot)+"\t./Mods\t-\n";r.entitlement_policy+=two(p.slot)+"\t"+std::string(kEntitlementLegacyParity)+"\n";}
    for(const auto&a:hakkenAllocated){r.active_map+=two(a.slot)+"\tMISSION\t"+a.pack->id+"\thakken-import\t"+a.pack->pack_id+"\n";r.provider_map+=two(a.slot)+"\t./Mods\t-\n";r.entitlement_policy+=two(a.slot)+"\t"+std::string(kEntitlementLegacyParity)+"\n";}
    std::string contentGen=sha(identity+"/mode").substr(0,24);r.mode_list="#format\tmppp-mode-config-list-v1\n#generation\t"+r.generation+"\n#content_generation\t"+contentGen+"\n#slot\tbundle_id\tpack_id\tapp_path\tsha256\n";bool anyMode=false,anyBundleMode=false,allMode=true;Array compositeModeRows;std::map<std::string,FileRoute> fileRoutes;std::map<std::string,std::map<std::string,SharedRef>> sharedByBundle;for(const auto&b:bs)sharedByBundle.emplace(b.id,shared_refs(mods,b));
    for(auto&a:r.allocations){auto packroot=a.b->dir/path_from_utf8(a.p->root);std::vector<AuthoredMission> ms;if(!a.p->legacy.enabled)ms=authored_of(*a.b,*a.p,packroot);auto&shared=sharedByBundle.at(a.b->id);std::string packProvider="-";if(a.p->legacy.enabled){build_legacy_import_view(tx,a,fileRoutes,shared);packProvider="./Mods/.edf6ml/shadow/"+a.view_rel;}else if(!ms.empty()){a.authored=true;build_pack_view(game,mods,tx,a,ms,fileRoutes,shared,&r);for(auto&c:thumbnail_claims(*a.b,*a.p,ms))r.thumbnails.push_back(std::move(c));packProvider="./Mods/.edf6ml/shadow/"+a.view_rel;}else if(fs::is_directory(packroot/"override")){packProvider="./Mods/MissionBundles/"+a.b->folder+"/"+a.p->root+"/override";add_shared_routes_for_root(fileRoutes,a.slot,'P',a.p->root+"/override",shared);}std::string bundleProvider="-";if(!a.b->override_rel.empty()){bundleProvider="./Mods/MissionBundles/"+a.b->folder+"/"+a.b->override_rel;add_shared_routes_for_root(fileRoutes,a.slot,'B',a.b->override_rel,shared);}r.active_map+=two(a.slot)+"\t"+a.b->folder+"\t"+a.p->root+"\t"+a.b->id+"\t"+a.p->id+"\n";r.provider_map+=two(a.slot)+"\t"+packProvider+"\t"+bundleProvider+"\n";r.entitlement_policy+=two(a.slot)+"\t"+std::string(entitlement_policy_for_pack(*a.p))+"\n";if(!has_mode_source(*a.p)){allMode=false;continue;}anyMode=true;anyBundleMode=true;const int source=effective_mode_source(*a.p,a.slot);std::vector<std::uint8_t> cfgSource;if(uses_vanilla_parity_template(*a.p))cfgSource=vanilla::read_cached(game,mods,"DefaultPackage/CONFIG.SGO");else cfgSource=read_bytes(packroot/path_from_utf8(a.p->mode.path));auto cfg=mode_config_bytes(cfgSource,source,a.slot,a.p->legacy.enabled?&a.p->legacy:nullptr,uses_vanilla_parity_template(*a.p),a.p->limits?&*a.p->limits:nullptr);auto cfgDoc=sgo::to_json(sgo::decode(cfg));
        const auto*vars=cfgDoc.get("variables");
        if(!vars||!vars->is_array()||vars->array().empty())throw std::runtime_error("composite mode CONFIG lacks variables");
        const auto*rows=vars->array()[0].get("value");
        if(!rows||!rows->is_array()||rows->array().empty())throw std::runtime_error("composite ModeList is empty");
        for(const auto&row:rows->array())compositeModeRows.push_back(row);
        auto rel="MissionBundles/_runtime/ModeConfigs/"+contentGen+"/MP"+two(a.slot)+"_"+a.b->id+"_"+a.p->id+".sgo";publish::write_file(tx.path(rel),cfg);r.mode_list+=two(a.slot)+"\t"+a.b->id+"\t"+a.p->id+"\tapp:/"+rel+"\t"+sha_bytes(cfg)+"\n";}
    r.semantic_overlays=build_display_overlays(tx,r.allocations,contentGen);
    if(!compositeModeRows.empty())r.semantic_overlays.push_back(build_mode_composite(tx,compositeModeRows,contentGen));
    Array hakkenModeRows;for(const auto&a:hakkenAllocated)for(const auto&row:a.rows)hakkenModeRows.push_back(row);
    if(!hakkenModeRows.empty()){
        auto baseCfg=codec::decode(effective_baseline_bytes(game,mods,"DefaultPackage/CONFIG.SGO"));
        r.semantic_overlays.push_back(build_hakken_mode_overlay(tx,hakkenModeRows,baseCfg.value,contentGen));
        auto txt=build_hakken_text_overlays(game,mods,tx,hakkenAllocated,contentGen);r.semantic_overlays.insert(r.semantic_overlays.end(),txt.begin(),txt.end());anyMode=true;
    }
    if(anyMode){
        // The marker binds the runtime's "base CONFIG is composite" branch to this exact prepared generation.
        publish::write_file(tx.path("MISSION_MODE_COMPOSITE_V1.txt"),
            "EDF6ML_MISSION_MODE_COMPOSITE_V1\n#generation\t"+r.generation+"\n#rows\t"+std::to_string(compositeModeRows.size()+hakkenModeRows.size())+"\nEOF\n");
    }
    if(anyBundleMode&&!allMode) throw std::runtime_error("MissionBundle mode source must be all-or-none");
    if(anyBundleMode&&fs::is_regular_file(mods/"DefaultPackage"/"CONFIG.SGO")){const auto occupied=flat_config_mission_slots(mods/"DefaultPackage"/"CONFIG.SGO");for(const auto&a:r.allocations)if(has_mode_source(*a.p)&&occupied.count(a.slot))throw std::runtime_error("CONFIG-less MissionBundle target slot conflicts with flat DefaultPackage/CONFIG.SGO: MP"+two(a.slot));}
    r.provider_map+="EOF\n";r.entitlement_policy+="EOF\n";r.mode_list+="EOF\n";r.registry_json=json::canonical(Value(reg))+"\n";for(const auto&[_,fr]:fileRoutes)r.file_routes.push_back(fr);
    publish::write_file(tx.path("MISSION_ACTIVE_SLOT_MAP.tsv"),r.active_map);
    publish::write_file(tx.path("MISSION_PROVIDER_MAP_V1.tsv"),r.provider_map);
    publish::write_file(tx.path("MISSION_ENTITLEMENT_POLICY_V1.tsv"),r.entitlement_policy);
    publish::write_file(tx.path("MISSION_FILE_ROUTE_V1.tsv"),file_route_text(r.file_routes));
    if(anyBundleMode) publish::write_file(tx.path("MODE_CONFIG_LIST_V1.tsv"),r.mode_list);
    // Allocation pointers are only an internal prepare-time convenience. `bs` is local,
    // so never expose dangling pointers through the returned Result. Keep the stable
    // logical_key + slot as the post-prepare identity surface.
    for(auto& a:r.allocations){a.b=nullptr;a.p=nullptr;}
    return r;
}
inline void commit_registry(const fs::path&mods,std::string_view data){(void)parse_registry_text(std::string(data),registry_path(mods));atomic_registry_file(registry_path(mods),data);atomic_registry_file(registry_backup_path(mods),data);if(registry_text(registry_path(mods))!=registry_text(registry_backup_path(mods)))throw std::runtime_error("MissionBundle registry mirror mismatch");}
}
