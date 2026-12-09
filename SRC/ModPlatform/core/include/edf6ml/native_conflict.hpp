#pragma once
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include "edf6ml/native_atomic_file.hpp"
#include "edf6ml/native_json.hpp"
#include "edf6ml/native_semantic_merge.hpp"
#include "edf6ml/sha256_tiny.hpp"

namespace edf6ml::core::conflict {
namespace fs=std::filesystem;
using json::Value; using json::Object; using json::Array;
inline constexpr std::string_view kFormat="edf6ml-conflict-resolutions-v1";
inline constexpr std::string_view kPendingFormat="edf6ml-conflicts-pending-v1";

inline std::string fold(std::string s){for(auto&c:s)if(c>='A'&&c<='Z')c=char(c+32);return s;}
inline std::string hex(const std::array<std::uint8_t,32>&h){static constexpr char d[]="0123456789abcdef";std::string o(64,'0');for(std::size_t i=0;i<h.size();++i){o[i*2]=d[h[i]>>4];o[i*2+1]=d[h[i]&15];}return o;}
inline std::string sha(std::string_view s){return hex(mppp::sha256tiny::bytes(s.data(),s.size()));}
inline std::string read_text(const fs::path&p){std::ifstream f(p,std::ios::binary);if(!f)return {};return std::string((std::istreambuf_iterator<char>(f)),{});}
inline void write_atomic(const fs::path&p,std::string_view s){atomicfile::write(p,s);}
inline Value candidate_json(const semantic_merge::Candidate&c){Object o;if(c.missing){o["state"]="deleted";}else{o["state"]="value";o["value"]=c.value;}return Value(std::move(o));}
inline Value optional_json(const std::optional<Value>&v){Object o;if(!v)o["state"]="absent";else{o["state"]="value";o["value"]=*v;}return Value(std::move(o));}
inline Object empty_doc(){Object d;d["format"]=std::string(kFormat);d["decisions"]=Object{};return d;}

struct Pending {
    std::string id;
    std::string resource;
    std::string path;
    std::string kind;
    std::string note;
    std::map<std::string,semantic_merge::Candidate> variants;
    std::optional<Value> baseline;
    std::string suggested;
};

class Store {
public:
    Store(fs::path path,std::string resource,std::map<std::string,std::string> providerTokens,std::vector<std::string> providerOrder)
      :path_(std::move(path)),resource_(std::move(resource)),provider_tokens_(std::move(providerTokens)),provider_order_(std::move(providerOrder)){load();}

    std::string identity(const semantic_merge::Conflict&c) const {
        Object payload;
        payload["resource"]=fold(resource_);
        payload["path"]=c.path;
        payload["kind"]=c.kind;
        payload["baseline"]=optional_json(c.baseline);
        Object variants,tokens;
        for(const auto&[provider,v]:c.variants){variants[provider]=candidate_json(v);auto it=provider_tokens_.find(provider);tokens[provider]=it==provider_tokens_.end()?std::string{}:it->second;}
        payload["variants"]=std::move(variants);
        payload["provider_tokens"]=std::move(tokens);
        return sha(json::canonical(Value(std::move(payload))));
    }

    std::optional<std::string> resolve(const semantic_merge::Conflict&c){
        const auto id=identity(c);
        if(auto chosen=stored_choice(id,c)){applied_.push_back({id,resource_,c.path,c.kind,c.note,c.variants,c.baseline,*chosen});return chosen;}
        std::string suggested;
        for(auto it=provider_order_.rbegin();it!=provider_order_.rend();++it)if(c.variants.count(*it)){suggested=*it;break;}
        pending_.push_back({id,resource_,c.path,c.kind,c.note,c.variants,c.baseline,suggested});
        return std::nullopt;
    }

    void save_provider(std::string_view id,std::string_view provider){
        Object row;row["mode"]="provider";row["provider"]=std::string(provider);decisions()[std::string(id)]=std::move(row);persist();
    }
    void save_load_order(std::string_view id){Object row;row["mode"]="load_order";decisions()[std::string(id)]=std::move(row);persist();}
    void erase(std::string_view id){decisions().erase(std::string(id));persist();}
    const std::vector<Pending>& pending()const{return pending_;}
    const std::vector<Pending>& applied()const{return applied_;}
    void clear_runtime_lists(){pending_.clear();applied_.clear();}
    const fs::path& path()const{return path_;}

    Value pending_document() const {
        Object root;root["format"]=std::string(kPendingFormat);root["resource"]=resource_;root["count"]=double(pending_.size());Array rows;
        for(const auto&p:pending_){Object r;r["conflict_id"]=p.id;r["resource"]=p.resource;r["path"]=p.path;r["kind"]=p.kind;r["note"]=p.note;r["baseline"]=optional_json(p.baseline);r["suggested_load_order_winner"]=p.suggested;Array parts;for(const auto&[n,v]:p.variants){Object q;q["provider"]=n;auto it=provider_tokens_.find(n);q["content_token"]=it==provider_tokens_.end()?std::string{}:it->second;q["candidate"]=candidate_json(v);parts.emplace_back(std::move(q));}r["participants"]=std::move(parts);rows.emplace_back(std::move(r));}root["conflicts"]=std::move(rows);return Value(std::move(root));
    }
private:
    fs::path path_;std::string resource_;std::map<std::string,std::string> provider_tokens_;std::vector<std::string> provider_order_;Object doc_;std::vector<Pending>pending_,applied_;
    void load(){doc_=empty_doc();if(!fs::is_regular_file(path_))return;try{auto v=json::parse(read_text(path_));if(!v.is_object()||v.string_or("format")!=kFormat)return;auto*d=v.get("decisions");if(!d||!d->is_object())return;doc_=v.object();}catch(...){doc_=empty_doc();}}
    Object& decisions(){auto it=doc_.find("decisions");if(it==doc_.end()||!it->second.is_object())it=doc_.insert_or_assign("decisions",Object{}).first;return it->second.object();}
    void persist(){write_atomic(path_,json::canonical(Value(doc_))+"\n");}
    std::optional<std::string> stored_choice(const std::string&id,const semantic_merge::Conflict&c){auto&d=decisions();auto it=d.find(id);if(it==d.end()||!it->second.is_object())return std::nullopt;auto mode=it->second.string_or("mode");if(mode=="provider"){auto p=it->second.string_or("provider");if(c.variants.count(p))return p;return std::nullopt;}if(mode=="load_order"){for(auto q=provider_order_.rbegin();q!=provider_order_.rend();++q)if(c.variants.count(*q))return *q;}return std::nullopt;}
};

inline fs::path state_path(const fs::path&mods){return mods/".edf6ml"/"state"/"CONFLICT_RESOLUTIONS.json";}
inline Object load_state_document(const fs::path&p){
    auto d=empty_doc();if(!fs::is_regular_file(p))return d;try{auto v=json::parse(read_text(p));if(!v.is_object()||v.string_or("format")!=kFormat)return d;auto*rows=v.get("decisions");if(!rows||!rows->is_object())return d;return v.object();}catch(...){return d;}
}
inline void save_provider_decision(const fs::path&mods,std::string_view id,std::string_view provider){
    auto p=state_path(mods);auto d=load_state_document(p);auto it=d.find("decisions");if(it==d.end()||!it->second.is_object())it=d.insert_or_assign("decisions",Object{}).first;Object row;row["mode"]="provider";row["provider"]=std::string(provider);it->second.object()[std::string(id)]=std::move(row);write_atomic(p,json::canonical(Value(std::move(d)))+"\n");
}
inline void save_load_order_decision(const fs::path&mods,std::string_view id){
    auto p=state_path(mods);auto d=load_state_document(p);auto it=d.find("decisions");if(it==d.end()||!it->second.is_object())it=d.insert_or_assign("decisions",Object{}).first;Object row;row["mode"]="load_order";it->second.object()[std::string(id)]=std::move(row);write_atomic(p,json::canonical(Value(std::move(d)))+"\n");
}
inline fs::path pending_path(const fs::path&mods){return mods/".edf6ml"/"state"/"CONFLICTS_PENDING.json";}
inline void write_pending(const fs::path&mods,const Value&doc){auto p=pending_path(mods);fs::create_directories(p.parent_path());auto count=doc.get("count");if(count&&count->is_num()&&count->num()==0){std::error_code ec;fs::remove(p,ec);return;}write_atomic(p,json::canonical(doc)+"\n");}
inline void clear_pending(const fs::path&mods){std::error_code ec;fs::remove(pending_path(mods),ec);}
}
