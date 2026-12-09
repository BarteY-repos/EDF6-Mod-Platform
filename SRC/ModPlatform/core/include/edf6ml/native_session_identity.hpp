#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::core::session {

inline constexpr std::array<std::uint8_t,4> kMagic{{'E','6','M','S'}};
inline constexpr std::uint8_t kVersion=1;
inline constexpr std::size_t kDigestBytes=32;
inline constexpr std::size_t kMaxLogicalKeyBytes=127;
inline constexpr std::size_t kFixedHeaderBytes=76;

enum class MessageType:std::uint8_t { Hello=1, Reply=2 };
enum class ReplyStatus:std::uint8_t {
    Match=0,
    MissingContent=1,
    HashMismatch=2,
    ProtocolMismatch=3,
    InvalidMessage=4,
    AmbiguousIdentity=5,
    SchemaMismatch=6
};

struct ContentEntry {
    std::string logical_key;
    std::string active_content_sha256;
    std::string schema_sha256;
    int physical_slot=-1;
};
struct Hello {
    std::string logical_key;
    std::string active_content_sha256;
    std::string schema_sha256;
    int host_physical_slot=-1;
};
struct Reply {
    ReplyStatus status=ReplyStatus::InvalidMessage;
    std::string logical_key;
    std::string active_content_sha256;
    std::string schema_sha256;
    int local_physical_slot=-1;
};
struct SlotTranslation { int host_physical_slot=-1; int local_physical_slot=-1; };

inline int hex_nibble(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;}
inline std::array<std::uint8_t,kDigestBytes> parse_sha256(std::string_view s){
    if(s.size()!=64)throw std::runtime_error("session digest must be 64 hex chars");
    std::array<std::uint8_t,kDigestBytes> out{};
    for(std::size_t i=0;i<out.size();++i){int a=hex_nibble(s[i*2]),b=hex_nibble(s[i*2+1]);if(a<0||b<0)throw std::runtime_error("session digest contains non-hex byte");out[i]=std::uint8_t((a<<4)|b);}return out;
}
// HF15 reconciliation: keep the Core wire contract aligned with active HF14
// runtime validation. Parsing legacy SESSION_CONTENT diagnostics is separate.
inline bool real_digest(std::string_view s) noexcept {
    if(s.size()!=64)return false;
    bool nonzero=false;
    for(char c:s){if(hex_nibble(c)<0)return false;if(c!='0')nonzero=true;}
    return nonzero;
}
inline std::string to_hex(const std::uint8_t*p,std::size_t n){static constexpr char h[]="0123456789abcdef";std::string s;s.resize(n*2);for(std::size_t i=0;i<n;++i){s[i*2]=h[p[i]>>4];s[i*2+1]=h[p[i]&15];}return s;}
inline void validate_slot(int s){if(s<3||s>99)throw std::runtime_error("session MissionPack slot out of range");}
inline void validate_logical_key(std::string_view s){if(s.empty()||s.size()>kMaxLogicalKeyBytes)throw std::runtime_error("session logical identity length invalid");for(unsigned char c:s)if(c<0x21||c>0x7e)throw std::runtime_error("session logical identity must be printable ASCII");}

inline std::vector<std::uint8_t> encode_common(MessageType type,ReplyStatus status,int slot,std::string_view key,std::string_view content,std::string_view schema){
    validate_slot(slot);validate_logical_key(key);
    if(!real_digest(content)||!real_digest(schema))throw std::runtime_error("session wire zero/invalid content or schema digest");
    auto c=parse_sha256(content),sc=parse_sha256(schema);
    std::vector<std::uint8_t> out(kFixedHeaderBytes+key.size(),0);
    std::copy(kMagic.begin(),kMagic.end(),out.begin());out[4]=kVersion;out[5]=std::uint8_t(type);out[6]=std::uint8_t(status);out[7]=std::uint8_t(slot);out[8]=std::uint8_t(key.size());
    std::copy(c.begin(),c.end(),out.begin()+12);std::copy(sc.begin(),sc.end(),out.begin()+44);std::copy(key.begin(),key.end(),out.begin()+kFixedHeaderBytes);return out;
}
inline std::vector<std::uint8_t> encode(const Hello&h){return encode_common(MessageType::Hello,ReplyStatus::Match,h.host_physical_slot,h.logical_key,h.active_content_sha256,h.schema_sha256);}
inline std::vector<std::uint8_t> encode(const Reply&r){int slot=r.local_physical_slot;if(slot<3||slot>99)slot=3;return encode_common(MessageType::Reply,r.status,slot,r.logical_key,r.active_content_sha256,r.schema_sha256);}

struct Decoded { MessageType type; ReplyStatus status; int slot; std::string logical_key,active_content_sha256,schema_sha256; };
inline Decoded decode(const std::vector<std::uint8_t>&b){
    if(b.size()<kFixedHeaderBytes)throw std::runtime_error("session frame truncated");
    if(!std::equal(kMagic.begin(),kMagic.end(),b.begin()))throw std::runtime_error("session frame magic mismatch");
    if(b[4]!=kVersion)throw std::runtime_error("session protocol version mismatch");
    const auto type=MessageType(b[5]);
    if(type!=MessageType::Hello&&type!=MessageType::Reply)throw std::runtime_error("session message type invalid");
    const auto st=ReplyStatus(b[6]);
    if(std::uint8_t(st)>std::uint8_t(ReplyStatus::SchemaMismatch))throw std::runtime_error("session reply status invalid");
    if(type==MessageType::Hello&&st!=ReplyStatus::Match)throw std::runtime_error("session HELLO status invalid");
    const int slot=b[7];validate_slot(slot);
    const std::size_t n=b[8];
    if(n==0||n>kMaxLogicalKeyBytes||b.size()!=kFixedHeaderBytes+n)throw std::runtime_error("session logical identity frame length invalid");
    for(std::size_t i=9;i<12;++i)if(b[i]!=0)throw std::runtime_error("session reserved header bytes nonzero");
    std::string key(reinterpret_cast<const char*>(b.data()+kFixedHeaderBytes),n);validate_logical_key(key);
    const auto content=to_hex(b.data()+12,32),schema=to_hex(b.data()+44,32);
    if(!real_digest(content)||!real_digest(schema))throw std::runtime_error("session wire zero/invalid content or schema digest");
    return {type,st,slot,key,content,schema};
}

inline Reply resolve(const Hello&h,const std::vector<ContentEntry>&catalog){
    Reply r;r.logical_key=h.logical_key;r.active_content_sha256=h.active_content_sha256;r.schema_sha256=h.schema_sha256;
    try{validate_slot(h.host_physical_slot);validate_logical_key(h.logical_key);
        if(!real_digest(h.active_content_sha256)||!real_digest(h.schema_sha256))throw std::runtime_error("placeholder session digest");
    }catch(...){r.status=ReplyStatus::InvalidMessage;return r;}
    std::vector<const ContentEntry*> m;for(const auto&e:catalog)if(e.logical_key==h.logical_key)m.push_back(&e);if(m.empty()){r.status=ReplyStatus::MissingContent;return r;}if(m.size()!=1){r.status=ReplyStatus::AmbiguousIdentity;return r;}
    const auto&e=*m.front();r.local_physical_slot=e.physical_slot;r.active_content_sha256=e.active_content_sha256;r.schema_sha256=e.schema_sha256;
    try{validate_slot(e.physical_slot);validate_logical_key(e.logical_key);
        if(!real_digest(e.active_content_sha256)||!real_digest(e.schema_sha256))throw std::runtime_error("placeholder catalog digest");
    }catch(...){r.status=ReplyStatus::InvalidMessage;return r;}
    // Schema is the Core wire/content-fingerprint algorithm version, not a hash
    // of the peer's locally installed bundle set. A different algorithm cannot
    // safely authorize a content digest match.
    if(parse_sha256(e.schema_sha256)!=parse_sha256(h.schema_sha256)){
        r.status=ReplyStatus::SchemaMismatch;return r;
    }
    if(parse_sha256(e.active_content_sha256)!=parse_sha256(h.active_content_sha256)){
        r.status=ReplyStatus::HashMismatch;return r;
    }
    r.status=ReplyStatus::Match;return r;
}
inline std::optional<SlotTranslation> translation(const Hello&h,const Reply&r){
    if(r.status!=ReplyStatus::Match||h.logical_key!=r.logical_key||
       !real_digest(h.active_content_sha256)||!real_digest(h.schema_sha256)||
       !real_digest(r.active_content_sha256)||!real_digest(r.schema_sha256)||
       parse_sha256(h.active_content_sha256)!=parse_sha256(r.active_content_sha256)||
       parse_sha256(h.schema_sha256)!=parse_sha256(r.schema_sha256))return std::nullopt;
    validate_slot(h.host_physical_slot);validate_slot(r.local_physical_slot);
    return SlotTranslation{h.host_physical_slot,r.local_physical_slot};
}
inline const char* reason(ReplyStatus s){switch(s){case ReplyStatus::Match:return "MATCH";case ReplyStatus::MissingContent:return "MISSING_CONTENT";case ReplyStatus::HashMismatch:return "HASH_MISMATCH";case ReplyStatus::ProtocolMismatch:return "PROTOCOL_MISMATCH";case ReplyStatus::InvalidMessage:return "INVALID_MESSAGE";case ReplyStatus::AmbiguousIdentity:return "AMBIGUOUS_IDENTITY";case ReplyStatus::SchemaMismatch:return "SCHEMA_MISMATCH";}return "INVALID_MESSAGE";}

}
