#pragma once
// E6MS v2 pure wire format for pre-commit admission. Not installed into EDF6.
// EOS remote PUID MUST be bound to the roster entry by the transport caller.
// This frame is not a replacement for EOS authentication or a native start gate.
#include "session_runtime.hpp"
#include "session_identity_policy.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::sessionrt::v2 {
inline constexpr std::uint8_t kVersion=2;
inline constexpr std::size_t kHeaderBytes=116;
inline constexpr std::size_t kMaxFrameBytes=kHeaderBytes+kMaxLogicalKeyBytes;
enum class Type : std::uint8_t { Hello=1, Reply=2 };
struct Message {
    Type type=Type::Hello;
    Status status=Status::Match;
    int host_slot=-1;
    int local_slot=-1;
    std::uint64_t generation=0;
    std::string room_sha256, logical_key, content_sha256, schema_sha256;
};
// A syntactically valid all-zero SHA is NOT proof of installed content.
// Keep this check at the wire boundary so it applies to both sides and also
// to callers that do not construct a ClientTicket.
inline bool RealDigest(std::string_view sha) noexcept {
    if(!IsHex(sha))return false;
    for(char c:sha)if(c!='0')return true;
    return false;
}
inline bool Validate(const Message& m) noexcept {
    if(!m.generation||!ValidKey(m.logical_key)||!RealDigest(m.room_sha256)||
       !RealDigest(m.content_sha256)||!RealDigest(m.schema_sha256)||!ValidSlot(m.host_slot)||
       std::uint8_t(m.status)>std::uint8_t(Status::SchemaMismatch))return false;
    if(m.type==Type::Hello)return m.status==Status::Match&&m.local_slot==-1;
    if(m.type==Type::Reply)return ValidSlot(m.local_slot);
    return false;
}
inline std::vector<std::uint8_t> Encode(const Message& m){
    if(!Validate(m))return {};
    std::vector<std::uint8_t> out(kHeaderBytes+m.logical_key.size(),0);
    std::copy(kMagic.begin(),kMagic.end(),out.begin());
    out[4]=kVersion;out[5]=std::uint8_t(m.type);out[6]=std::uint8_t(m.status);
    out[7]=std::uint8_t(m.host_slot);
    out[8]=m.type==Type::Hello?0:std::uint8_t(m.local_slot);
    out[9]=std::uint8_t(m.logical_key.size());
    for(unsigned n=0;n<8;++n)out[12+n]=std::uint8_t((m.generation>>(8*n))&255);
    if(!HexToBytes(m.room_sha256,out.data()+20)||
       !HexToBytes(m.content_sha256,out.data()+52)||
       !HexToBytes(m.schema_sha256,out.data()+84))return {};
    std::copy(m.logical_key.begin(),m.logical_key.end(),out.begin()+kHeaderBytes);
    return out;
}
inline bool Decode(const void* data,std::size_t bytes,Message& out){
    if(!data||bytes<kHeaderBytes||bytes>kMaxFrameBytes)return false;
    const auto* b=static_cast<const std::uint8_t*>(data);
    if(!std::equal(kMagic.begin(),kMagic.end(),b)||b[4]!=kVersion||
       b[5]<1||b[5]>2||b[6]>std::uint8_t(Status::SchemaMismatch)||
       b[10]!=0||b[11]!=0)return false;
    const auto n=b[9];if(n==0||n>kMaxLogicalKeyBytes||bytes!=kHeaderBytes+n)return false;
    Message m;
    m.type=Type(b[5]);m.status=Status(b[6]);m.host_slot=b[7];
    m.local_slot=m.type==Type::Hello?-1:b[8];
    if(m.type==Type::Hello&&b[8]!=0)return false;
    for(unsigned i=0;i<8;++i)m.generation|=std::uint64_t(b[12+i])<<(i*8);
    m.room_sha256=BytesToHex(b+20,32);
    m.content_sha256=BytesToHex(b+52,32);
    m.schema_sha256=BytesToHex(b+84,32);
    m.logical_key.assign(reinterpret_cast<const char*>(b+kHeaderBytes),n);
    if(!Validate(m))return false;
    out=std::move(m);return true;
}
inline bool SameSha(std::string_view a,std::string_view b) noexcept {
    if(!RealDigest(a)||!RealDigest(b))return false;
    for(std::size_t i=0;i<64;++i)if(Nibble(a[i])!=Nibble(b[i]))return false;
    return true;
}
inline bool ReplyMatchesHello(const Message& hello,const Message& reply,
                             identity::AuthoredAdmissionPolicy policy) noexcept {
    return Validate(hello)&&Validate(reply)&&
           hello.type==Type::Hello&&reply.type==Type::Reply&&
           reply.status==Status::Match&&hello.generation==reply.generation&&
           SameSha(hello.room_sha256,reply.room_sha256)&&
           identity::Compatible(hello.logical_key,hello.content_sha256,hello.schema_sha256,
                                reply.logical_key,reply.content_sha256,reply.schema_sha256,policy)&&
           hello.host_slot==reply.host_slot&&ValidSlot(reply.local_slot);
}
}
