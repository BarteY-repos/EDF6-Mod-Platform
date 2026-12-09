#pragma once
#include <algorithm>
#include <filesystem>
#include <functional>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include "edf6ml/native_conflict.hpp"
#include "edf6ml/native_json.hpp"
#include "edf6ml/native_package.hpp"

namespace edf6ml::core::conflict_flow {
namespace fs=std::filesystem;

enum class ActionKind { Cancel, Provider, LoadOrder, Disable };
struct Action { ActionKind kind{ActionKind::Cancel};std::string provider; };
struct Participant { std::string provider,label,display;bool deleted{};bool can_disable{}; };
struct Plan {
    std::string conflict_id,resource,path,kind,note,load_order_winner;
    std::vector<Participant> participants;
};
enum class Outcome { Resolved, Retry, Cancelled };
using Chooser=std::function<Action(const Plan&)>;

inline std::string shorten(std::string s,std::size_t limit=220){if(s.size()<=limit)return s;s.resize(limit);s+="...";return s;}
inline std::string candidate_display(const json::Value&v,bool&deleted){
    deleted=false;if(!v.is_object())return shorten(json::canonical(v));
    const auto state=v.string_or("state");if(state=="deleted"){deleted=true;return "<deleted>";}
    if(state=="value"){if(auto*p=v.get("value"))return shorten(json::canonical(*p));}
    return shorten(json::canonical(v));
}
inline std::vector<Plan> load_plans(const fs::path&mods){
    const auto p=conflict::pending_path(mods);if(!fs::is_regular_file(p))return {};
    auto d=json::parse(conflict::read_text(p));if(!d.is_object()||d.string_or("format")!=conflict::kPendingFormat)throw std::runtime_error("invalid pending conflict document");
    auto*rows=d.get("conflicts");if(!rows||!rows->is_array())throw std::runtime_error("pending conflict rows missing");
    auto*count=d.get("count");if(!count||!count->is_num()||json::exact_int(count->num(),"pending conflict count")<0||std::size_t(json::exact_int(count->num(),"pending conflict count"))!=rows->array().size())throw std::runtime_error("pending conflict count mismatch");
    std::map<std::string,std::string> labels;std::map<std::string,bool> canDisable;std::set<std::string> conflictIds;
    try{auto cat=package::discover(mods);for(const auto&q:cat.packages){labels[q.id]=q.name==q.id?q.id:q.name+" ["+q.id+"]";canDisable[q.id]=true;}}catch(...){/* planner already discovered successfully; labels are presentation-only */}
    std::vector<Plan> out;out.reserve(rows->array().size());
    for(const auto&r:rows->array()){
        if(!r.is_object()) throw std::runtime_error("pending conflict row is not an object");
        Plan q;q.conflict_id=r.string_or("conflict_id");q.resource=r.string_or("resource");q.path=r.string_or("path");q.kind=r.string_or("kind");q.note=r.string_or("note");q.load_order_winner=r.string_or("suggested_load_order_winner");if(q.conflict_id.empty())throw std::runtime_error("pending conflict id missing");if(!conflictIds.insert(q.conflict_id).second)throw std::runtime_error("duplicate pending conflict id: "+q.conflict_id);
        auto*parts=r.get("participants");if(!parts||!parts->is_array()||parts->array().empty())throw std::runtime_error("pending conflict participants missing");std::set<std::string> participantIds;
        for(const auto&x:parts->array()){
            if(!x.is_object()) throw std::runtime_error("pending participant is not an object");
            Participant pp;pp.provider=x.string_or("provider");if(pp.provider.empty())throw std::runtime_error("pending participant provider missing");if(!participantIds.insert(pp.provider).second)throw std::runtime_error("duplicate pending participant: "+pp.provider);auto it=labels.find(pp.provider);pp.label=it==labels.end()?pp.provider:it->second;pp.can_disable=canDisable.count(pp.provider)!=0;auto*c=x.get("candidate");if(!c)throw std::runtime_error("pending participant candidate missing");pp.display=candidate_display(*c,pp.deleted);q.participants.push_back(std::move(pp));
        }
        if(!q.load_order_winner.empty()&&!participantIds.count(q.load_order_winner))throw std::runtime_error("pending load-order winner is not a participant");
        out.push_back(std::move(q));
    }
    return out;
}
inline bool participant(const Plan&p,std::string_view id){return std::any_of(p.participants.begin(),p.participants.end(),[&](const Participant&x){return x.provider==id;});}
inline Outcome resolve_pending(const fs::path&mods,const Chooser&choose){
    if(!choose) throw std::runtime_error("conflict chooser missing");
    for(const auto&plan:load_plans(mods)){
        for(;;){const auto a=choose(plan);if(a.kind==ActionKind::Cancel)return Outcome::Cancelled;
            if(a.kind==ActionKind::Provider){if(!participant(plan,a.provider))throw std::runtime_error("conflict UI selected non-participant provider: "+a.provider);conflict::save_provider_decision(mods,plan.conflict_id,a.provider);break;}
            if(a.kind==ActionKind::LoadOrder){conflict::save_load_order_decision(mods,plan.conflict_id);break;}
            if(a.kind==ActionKind::Disable){if(!participant(plan,a.provider))throw std::runtime_error("conflict UI selected non-participant package: "+a.provider);package::disable_package(mods,a.provider);return Outcome::Retry;}
        }
    }
    return Outcome::Resolved;
}
}
