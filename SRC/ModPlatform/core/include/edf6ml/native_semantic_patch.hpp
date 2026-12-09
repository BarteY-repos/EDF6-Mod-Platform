#pragma once
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include "edf6ml/native_json.hpp"
#include "edf6ml/sha256_tiny.hpp"

namespace edf6ml::core::semantic_patch {
using json::Value;using json::Array;using json::Object;
inline constexpr std::string_view kFormat="edf6ml-sgo-semantic-patch-v1";
inline std::string lower(std::string s){for(char&c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
inline std::string norm_target(std::string s){std::replace(s.begin(),s.end(),'\\','/');while(!s.empty()&&s.front()=='/')s.erase(s.begin());while(!s.empty()&&s.back()=='/')s.pop_back();if(s.empty())throw std::runtime_error("unsafe semantic target");std::size_t st=0;while(st<s.size()){auto e=s.find('/',st);if(e==std::string::npos)e=s.size();auto p=std::string_view(s).substr(st,e-st);if(p.empty()||p=="."||p==".."||p.find(':')!=std::string_view::npos)throw std::runtime_error("unsafe semantic target: "+s);st=e+1;}auto l=lower(s);auto ends=[&](std::string_view x){return l.size()>=x.size()&&std::equal(x.rbegin(),x.rend(),l.rbegin());};if(!(ends(".sgo")||ends(".dsgo")||ends("_sgo")))throw std::runtime_error("semantic target is not SGO/DSGO: "+s);return s;}
inline std::string sha_json(const Value&v){auto s=json::canonical(v);auto h=mppp::sha256tiny::bytes(s.data(),s.size());static constexpr char x[]="0123456789abcdef";std::string o(64,'0');for(std::size_t i=0;i<h.size();++i){o[i*2]=x[h[i]>>4];o[i*2+1]=x[h[i]&15];}return o;}
inline bool same(const Value&a,const Value&b){return json::canonical(a)==json::canonical(b);}
inline bool scalar(const Value&v){return v.is_null()||v.is_bool()||v.is_num()||v.is_str();}
inline bool sgott_node(const Value&v){return v.is_object()&&v.get("type")&&v.get("value");}

inline std::map<std::string,Value> direct_record_candidates(const Value&el){std::map<std::string,Value>out;if(sgott_node(el)){auto*n=el.get("name");if(n&&n->is_str()&&!n->str().empty())out["@name"]=*n;}if(!el.is_object())return out;for(const auto&[k,v]:el.object()){if(k=="value"||k=="type")continue;if(scalar(v))out["."+k]=v;}auto*val=el.get("value");if(val&&val->is_array()){for(std::size_t i=0;i<val->array().size();++i){const auto&child=val->array()[i];if(sgott_node(child)){auto*cv=child.get("value");if(cv&&scalar(*cv)){std::string base="value."+std::to_string(i)+".value";out[base]=*cv;auto*cn=child.get("name");if(cn&&cn->is_str()&&!cn->str().empty())out[base+"["+cn->str()+"]"]=*cv;}}else if(scalar(child))out["value."+std::to_string(i)]=child;}}return out;}
inline std::optional<Value> candidate(const Value&el,std::string selector){auto m=direct_record_candidates(el);auto it=m.find(selector);if(it==m.end())return std::nullopt;return it->second;}

struct Step { enum class Kind{Key,Index,Selector};Kind kind{Kind::Key};std::string key;std::size_t index{};std::string selector;Value token; };
inline std::vector<std::string> split_segments(std::string_view path){if(path=="/")return {};if(path.empty()||path.front()!='/')throw std::runtime_error("invalid semantic path: "+std::string(path));std::vector<std::string>out;std::string buf;int depth=0;bool quote=false,esc=false;for(char c:path.substr(1)){if(quote){buf.push_back(c);if(esc)esc=false;else if(c=='\\')esc=true;else if(c=='\"')quote=false;continue;}if(c=='\"'){quote=true;buf.push_back(c);continue;}if(c=='['){++depth;buf.push_back(c);continue;}if(c==']'){--depth;if(depth<0)throw std::runtime_error("unbalanced semantic path");buf.push_back(c);continue;}if(c=='/'&&depth==0){if(buf.empty())throw std::runtime_error("empty semantic path segment");out.push_back(std::move(buf));buf.clear();continue;}buf.push_back(c);}if(quote||depth!=0||buf.empty())throw std::runtime_error("malformed semantic path");out.push_back(std::move(buf));return out;}
inline std::vector<Step> segment_steps(const std::string&seg){auto i=seg.find('[');if(i==std::string::npos){Step s;s.kind=Step::Kind::Key;s.key=seg;return {std::move(s)};}auto key=seg.substr(0,i),br=seg.substr(i);if(br.empty()||br.front()!='['||br.back()!=']')throw std::runtime_error("malformed semantic selector");int depth=0;bool quote=false,esc=false;std::size_t end=std::string::npos;for(std::size_t j=0;j<br.size();++j){char c=br[j];if(quote){if(esc)esc=false;else if(c=='\\')esc=true;else if(c=='\"')quote=false;continue;}if(c=='\"'){quote=true;continue;}if(c=='[')++depth;else if(c==']'){--depth;if(depth==0){end=j;break;}if(depth<0)break;}}if(end!=br.size()-1||depth!=0)throw std::runtime_error("malformed semantic selector");auto inside=br.substr(1,br.size()-2);std::vector<Step>out;if(!key.empty()){Step ks;ks.kind=Step::Kind::Key;ks.key=key;out.push_back(std::move(ks));}bool digits=!inside.empty()&&std::all_of(inside.begin(),inside.end(),[](unsigned char c){return std::isdigit(c)!=0;});if(digits){std::uint64_t n=0;for(char c:inside){n=n*10+std::uint64_t(c-'0');if(n>std::numeric_limits<std::size_t>::max())throw std::runtime_error("semantic index overflow");}Step s;s.kind=Step::Kind::Index;s.index=std::size_t(n);out.push_back(std::move(s));return out;}auto eq=inside.find('=');if(eq==std::string::npos)throw std::runtime_error("invalid semantic selector");auto sel=inside.substr(0,eq),tok=inside.substr(eq+1);while(!sel.empty()&&std::isspace((unsigned char)sel.front()))sel.erase(sel.begin());while(!sel.empty()&&std::isspace((unsigned char)sel.back()))sel.pop_back();if(sel.empty()||tok.empty())throw std::runtime_error("invalid semantic selector");Step s;s.kind=Step::Kind::Selector;s.selector=sel;s.token=json::parse(tok);out.push_back(std::move(s));return out;}
inline std::vector<Step> steps(std::string_view path){std::vector<Step>out;for(auto&seg:split_segments(path)){auto q=segment_steps(seg);out.insert(out.end(),std::make_move_iterator(q.begin()),std::make_move_iterator(q.end()));}return out;}
inline std::size_t selector_index(const Array&arr,std::string selector,const Value&token,bool must=true){bool occurrence=false;constexpr std::string_view suffix="#occurrence";if(selector.size()>=suffix.size()&&std::equal(suffix.rbegin(),suffix.rend(),selector.rbegin())){occurrence=true;selector.erase(selector.size()-suffix.size());}std::map<std::string,std::size_t>counts;auto target=json::canonical(token);for(std::size_t i=0;i<arr.size();++i){auto c=candidate(arr[i],selector);if(!c)continue;std::string cur;if(occurrence){auto raw=json::canonical(*c);auto n=counts[raw]++;Array pair;pair.push_back(*c);pair.emplace_back(double(n));cur=json::canonical(Value(std::move(pair)));}else cur=json::canonical(*c);if(cur==target)return i;}if(must)throw std::runtime_error("semantic selector not found");return std::numeric_limits<std::size_t>::max();}
inline Value& get_mut(Value&cur,const Step&s){if(s.kind==Step::Kind::Key){if(!cur.is_object())throw std::runtime_error("semantic key on non-object");auto it=cur.object().find(s.key);if(it==cur.object().end())throw std::runtime_error("missing semantic key: "+s.key);return it->second;}if(!cur.is_array())throw std::runtime_error("semantic index/selector on non-list");auto&arr=cur.array();std::size_t i=s.kind==Step::Kind::Index?s.index:selector_index(arr,s.selector,s.token,true);if(i>=arr.size())throw std::runtime_error("semantic array index OOB");return arr[i];}
inline const Value& get_const(const Value&cur,const Step&s){return get_mut(const_cast<Value&>(cur),s);}
inline Value& resolve(Value&doc,std::string_view path){auto st=steps(path);Value*cur=&doc;for(auto&x:st)cur=&get_mut(*cur,x);return *cur;}
inline std::pair<Value*,Step> parent(Value&doc,std::string_view path){auto st=steps(path);if(st.empty())throw std::runtime_error("root path has no parent");Value*cur=&doc;for(std::size_t i=0;i+1<st.size();++i)cur=&get_mut(*cur,st[i]);return {cur,std::move(st.back())};}
inline void require_old(const Value&actual,const Value&op){auto*old=op.get("old");if(old&&!same(actual,*old))throw std::runtime_error("semantic patch precondition mismatch");}
inline void assign(Value&par,const Step&s,const Value&v){if(s.kind==Step::Kind::Key){if(!par.is_object())throw std::runtime_error("semantic assignment on non-object");par.object()[s.key]=v;return;}if(!par.is_array())throw std::runtime_error("semantic assignment on non-list");auto&arr=par.array();auto i=s.kind==Step::Kind::Index?s.index:selector_index(arr,s.selector,s.token,true);if(i>=arr.size())throw std::runtime_error("semantic assignment index OOB");arr[i]=v;}
inline void remove(Value&par,const Step&s,const Value&op){if(s.kind==Step::Kind::Key){if(!par.is_object())throw std::runtime_error("semantic remove on non-object");auto it=par.object().find(s.key);if(it==par.object().end())throw std::runtime_error("semantic remove missing key");require_old(it->second,op);par.object().erase(it);return;}if(!par.is_array())throw std::runtime_error("semantic remove on non-list");auto&arr=par.array();auto i=s.kind==Step::Kind::Index?s.index:selector_index(arr,s.selector,s.token,true);if(i>=arr.size())throw std::runtime_error("semantic remove index OOB");require_old(arr[i],op);arr.erase(arr.begin()+std::ptrdiff_t(i));}
// For game ModeList rows, the first element is the stable mode name and the
// tenth element is the physical MissionPack ID. Identical legacy rows are
// idempotent, conflicting names/identities must fail rather than silently
// insert two menu items with one meaning.
inline std::pair<std::string,int> mode_row_identity(const Value&row){
    const auto*value=row.get("value");
    if(!value||!value->is_array()||value->array().size()<10)
        throw std::runtime_error("ModeList row has invalid shape");
    const auto&v=value->array();
    const auto*name=v[0].get("value");
    const auto*slot=v[9].get("value");
    if(!name||!name->is_str()||name->str().empty()||!slot||!slot->is_num())
        throw std::runtime_error("ModeList row missing mode name or physical slot");
    const int id=json::exact_int(slot->num(),"ModeList physical MissionPack");
    if(id<0||id>99)throw std::runtime_error("ModeList slot invalid");
    return {name->str(),id};
}
inline void ensure_mode_row(Value&doc,std::string_view path,const Value&row){
    auto&arrv=resolve(doc,path);
    if(!arrv.is_array())throw std::runtime_error("ModeList target is not a list");
    const auto wanted=mode_row_identity(row);
    // Detect duplicate names with different payloads, as well as exact duplicates
    // already present in the baseline or an earlier overlay operation.
    bool found=false;
    for(const auto&existing:arrv.array()){
        const auto id=mode_row_identity(existing);
        if(id.first!=wanted.first)continue;
        if(id.second!=wanted.second||!same(existing,row))
            throw std::runtime_error("conflicting ModeList mode name: "+wanted.first);
        if(found)throw std::runtime_error("duplicate existing ModeList row: "+wanted.first);
        found=true;
    }
    if(!found)arrv.array().push_back(row);
}
inline Value apply(const Value&base,const Value&patch,std::string_view target={}){if(!patch.is_object()||patch.string_or("format")!=kFormat)throw std::runtime_error("invalid semantic patch format");auto pt=norm_target(patch.string_or("target"));if(!target.empty()&&lower(pt)!=lower(norm_target(std::string(target))))throw std::runtime_error("semantic patch target mismatch");auto bsha=lower(patch.string_or("baseline_semantic_sha256"));if(!bsha.empty()&&bsha!=sha_json(base))throw std::runtime_error("semantic patch baseline SHA mismatch");auto*ops=patch.get("operations");if(!ops||!ops->is_array())throw std::runtime_error("semantic patch operations must be list");Value doc=base;for(const auto&op:*&ops->array()){if(!op.is_object())throw std::runtime_error("semantic patch operation is not object");auto typ=op.string_or("op"),path=op.string_or("path");if(typ=="replace-array-ambiguous")throw std::runtime_error("ambiguous array operation is not allowed: "+path);if(typ=="set"||typ=="replace"){auto*n=op.get("new");if(!n)throw std::runtime_error("semantic set/replace missing new");if(path=="/"){require_old(doc,op);doc=*n;}else{auto[par,last]=parent(doc,path);auto&actual=get_mut(*par,last);require_old(actual,op);assign(*par,last,*n);}continue;}if(typ=="add"){auto*n=op.get("new");if(!n)throw std::runtime_error("semantic add missing new");auto[par,last]=parent(doc,path);if(last.kind!=Step::Kind::Key||!par->is_object())throw std::runtime_error("semantic add supports object keys only");if(par->object().count(last.key))throw std::runtime_error("semantic add target exists");par->object()[last.key]=*n;continue;}if(typ=="remove"){auto[par,last]=parent(doc,path);remove(*par,last,op);continue;}if(typ=="add-record"){auto*n=op.get("new");if(!n)throw std::runtime_error("add-record missing new");auto st=steps(path);if(st.empty()||st.back().kind!=Step::Kind::Selector)throw std::runtime_error("add-record path must end selector");Value*cur=&doc;for(std::size_t i=0;i+1<st.size();++i)cur=&get_mut(*cur,st[i]);if(!cur->is_array())throw std::runtime_error("add-record parent not list");auto idx=selector_index(cur->array(),st.back().selector,st.back().token,false);if(idx!=std::numeric_limits<std::size_t>::max())throw std::runtime_error("add-record target exists");cur->array().push_back(*n);continue;}if(typ=="remove-record"){auto[par,last]=parent(doc,path);if(last.kind!=Step::Kind::Selector)throw std::runtime_error("remove-record path must end selector");remove(*par,last,op);continue;}if(typ=="ensure-mode-row"){
            if(norm_target(pt)!="DefaultPackage/CONFIG.SGO"||path!="/variables[@name=\"ModeList\"]/value")
                throw std::runtime_error("ensure-mode-row on unsupported target");
            const auto*n=op.get("new");if(!n)throw std::runtime_error("ensure-mode-row missing new");
            ensure_mode_row(doc,path,*n);continue;
        }
        if(typ=="add-set-item"||typ=="remove-set-item"){auto&arrv=resolve(doc,path);if(!arrv.is_array())throw std::runtime_error("set-item target not list");auto*v=op.get(typ=="add-set-item"?"new":"old");if(!v)throw std::runtime_error("set-item missing value");auto&arr=arrv.array();std::vector<std::size_t>matches;for(std::size_t i=0;i<arr.size();++i)if(same(arr[i],*v))matches.push_back(i);if(typ=="add-set-item"){if(!matches.empty())throw std::runtime_error("set item already exists");arr.push_back(*v);}else{if(matches.size()!=1)throw std::runtime_error("set item remove requires exactly one match");arr.erase(arr.begin()+std::ptrdiff_t(matches.front()));}continue;}throw std::runtime_error("unsupported semantic patch op: "+typ);}auto expected=lower(patch.string_or("result_semantic_sha256"));if(!expected.empty()&&expected!=sha_json(doc))throw std::runtime_error("semantic patch result SHA mismatch");return doc;}
}
