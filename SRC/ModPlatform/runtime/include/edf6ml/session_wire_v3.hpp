#pragma once
// E6MS v3 transcript. HF22 adds an authenticated vanilla-reset control pair so
// a modded room can switch from a custom MissionPack back to native MP00/01/02
// without letting a transient vanilla UserSync disarm an in-flight custom gate.
#include "session_identity_policy.hpp"
#include "session_source_bridge_admission.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::sessionrt::v3 {
inline constexpr std::uint8_t kVersion=3;
inline constexpr std::size_t kHeaderBytes=117;
inline constexpr std::size_t kMaxAliasBytes=kMaxLogicalKeyBytes;
inline constexpr std::size_t kMaxFrameBytes=kHeaderBytes+kMaxLogicalKeyBytes+kMaxAliasBytes;
enum class Type : std::uint8_t { Hello=1, Reply=2, VanillaReset=3, VanillaAck=4 };
enum class Proof : std::uint8_t { None=0, DirectIdentity=1, SourceBridge=2 };
struct Message {
    Type type=Type::Hello;
    Status status=Status::Match;
    Proof proof=Proof::None;
    identity::AuthoredAdmissionPolicy policy=identity::AuthoredAdmissionPolicy::AuthorityV5LogicalIdentity;
    int host_slot=-1, local_slot=-1;
    std::uint64_t generation=0;
    std::string room_sha256, logical_key, source_alias, content_sha256, schema_sha256;
};
inline bool RealDigest(std::string_view sha) noexcept {return sessionrt::RealDigest(sha);}
inline bool ValidAlias(std::string_view key) noexcept {return key.empty() || sourcebridge::ValidSourceKey(key);}
inline bool VanillaSlot(int s) noexcept {return s>=0&&s<3;}
inline bool ControlType(Type t) noexcept {return t==Type::VanillaReset||t==Type::VanillaAck;}
inline bool Validate(const Message& m) noexcept {
    if(!m.generation||!RealDigest(m.room_sha256)||m.source_alias.size()>kMaxAliasBytes||
       std::uint8_t(m.status)>std::uint8_t(Status::SchemaMismatch)||
       std::uint8_t(m.policy)>std::uint8_t(identity::AuthoredAdmissionPolicy::StrictByteEquality))return false;
    if(ControlType(m.type)){
        return VanillaSlot(m.host_slot)&&m.local_slot==-1&&m.status==Status::Match&&m.proof==Proof::None&&
               m.policy==identity::AuthoredAdmissionPolicy::AuthorityV5LogicalIdentity&&m.logical_key.empty()&&
               m.source_alias.empty()&&m.content_sha256.empty()&&m.schema_sha256.empty();
    }
    if(!ValidKey(m.logical_key)||!RealDigest(m.content_sha256)||!RealDigest(m.schema_sha256)||!ValidSlot(m.host_slot)||!ValidAlias(m.source_alias))return false;
    if(m.type==Type::Hello)
        return m.status==Status::Match&&m.proof==Proof::None&&m.local_slot==-1;
    if(m.type!=Type::Reply)return false;
    if(m.status!=Status::Match)return m.proof==Proof::None&&m.local_slot==-1;
    if(!ValidSlot(m.local_slot))return false;
    if(m.proof==Proof::DirectIdentity)return true;
    if(m.proof==Proof::SourceBridge)return !m.source_alias.empty();
    return false;
}
inline std::vector<std::uint8_t> Encode(const Message& m){
    if(!Validate(m))return {};
    const bool control=ControlType(m.type);
    if(m.logical_key.size()>255||m.source_alias.size()>255)return {};
    std::vector<std::uint8_t> out(kHeaderBytes+m.logical_key.size()+m.source_alias.size(),0);
    std::copy(kMagic.begin(),kMagic.end(),out.begin());
    out[4]=kVersion;out[5]=std::uint8_t(m.type);out[6]=std::uint8_t(m.status);out[7]=std::uint8_t(m.proof);
    out[8]=std::uint8_t(m.policy);out[9]=std::uint8_t(m.host_slot);
    out[10]=(!control&&m.type==Type::Reply&&m.status==Status::Match)?std::uint8_t(m.local_slot):0;
    out[11]=std::uint8_t(m.logical_key.size());out[12]=std::uint8_t(m.source_alias.size());
    for(unsigned n=0;n<8;++n)out[13+n]=std::uint8_t((m.generation>>(8*n))&255);
    if(!HexToBytes(m.room_sha256,out.data()+21))return {};
    if(!control){
        if(!HexToBytes(m.content_sha256,out.data()+53)||!HexToBytes(m.schema_sha256,out.data()+85))return {};
        auto p=out.begin()+kHeaderBytes;
        p=std::copy(m.logical_key.begin(),m.logical_key.end(),p);
        std::copy(m.source_alias.begin(),m.source_alias.end(),p);
    }
    return out;
}
inline bool Decode(const void* data,std::size_t bytes,Message& out){
    if(!data||bytes<kHeaderBytes||bytes>kMaxFrameBytes)return false;
    const auto* b=static_cast<const std::uint8_t*>(data);
    if(!std::equal(kMagic.begin(),kMagic.end(),b)||b[4]!=kVersion||b[5]<1||b[5]>4||
       b[6]>std::uint8_t(Status::SchemaMismatch)||b[7]>std::uint8_t(Proof::SourceBridge)||
       b[8]>std::uint8_t(identity::AuthoredAdmissionPolicy::StrictByteEquality))return false;
    const auto type=Type(b[5]);const bool control=ControlType(type);const std::size_t nk=b[11],na=b[12];
    if(control){if(nk||na||bytes!=kHeaderBytes||b[10]!=0)return false;}
    else if(!nk||nk>kMaxLogicalKeyBytes||na>kMaxAliasBytes||bytes!=kHeaderBytes+nk+na)return false;
    Message m;m.type=type;m.status=Status(b[6]);m.proof=Proof(b[7]);m.policy=identity::AuthoredAdmissionPolicy(b[8]);m.host_slot=b[9];
    m.local_slot=(!control&&m.type==Type::Reply&&m.status==Status::Match)?b[10]:-1;
    if(!control&&(m.type==Type::Hello||m.status!=Status::Match)&&b[10]!=0)return false;
    for(unsigned i=0;i<8;++i)m.generation|=std::uint64_t(b[13+i])<<(i*8);
    m.room_sha256=BytesToHex(b+21,32);
    if(!control){
        m.content_sha256=BytesToHex(b+53,32);m.schema_sha256=BytesToHex(b+85,32);
        const char* chars=reinterpret_cast<const char*>(b+kHeaderBytes);
        m.logical_key.assign(chars,nk);m.source_alias.assign(chars+nk,na);
    }
    if(!Validate(m))return false;
    out=std::move(m);return true;
}
inline bool SameSha(std::string_view a,std::string_view b) noexcept {return SameDigest(a,b);}
inline bool SameTranscript(const Message& hello,const Message& reply) noexcept {
    return Validate(hello)&&Validate(reply)&&hello.type==Type::Hello&&reply.type==Type::Reply&&
           hello.generation==reply.generation&&hello.host_slot==reply.host_slot&&hello.policy==reply.policy&&
           SameSha(hello.room_sha256,reply.room_sha256)&&hello.logical_key==reply.logical_key&&
           hello.source_alias==reply.source_alias&&SameDigest(hello.schema_sha256,reply.schema_sha256);
}
inline bool ReplyMatchesHello(const Message& hello,const Message& reply) noexcept {
    if(!SameTranscript(hello,reply)||reply.status!=Status::Match)return false;
    if(reply.proof==Proof::DirectIdentity)
        return identity::Compatible(hello.logical_key,hello.content_sha256,hello.schema_sha256,
                                    reply.logical_key,reply.content_sha256,reply.schema_sha256,hello.policy);
    if(reply.proof==Proof::SourceBridge)
        return !hello.source_alias.empty()&&sourcebridge::ValidSourceKey(hello.source_alias)&&
               SameDigest(hello.content_sha256,reply.content_sha256);
    return false;
}
inline bool RefusalMatchesHello(const Message& hello,const Message& reply) noexcept {
    return SameTranscript(hello,reply)&&reply.type==Type::Reply&&reply.status!=Status::Match&&
           SameDigest(hello.content_sha256,reply.content_sha256)&&reply.proof==Proof::None&&reply.local_slot==-1;
}
inline bool SameVanillaTranscript(const Message& reset,const Message& ack) noexcept {
    return Validate(reset)&&Validate(ack)&&reset.type==Type::VanillaReset&&ack.type==Type::VanillaAck&&
           reset.generation==ack.generation&&reset.host_slot==ack.host_slot&&
           SameDigest(reset.room_sha256,ack.room_sha256);
}
inline bool VanillaAckMatchesReset(const Message& reset,const Message& ack) noexcept {return SameVanillaTranscript(reset,ack);}
} // namespace edf6ml::sessionrt::v3
