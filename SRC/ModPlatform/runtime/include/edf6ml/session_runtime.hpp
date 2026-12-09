#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace edf6ml::sessionrt {
inline constexpr std::array<std::uint8_t,4> kMagic{{'E','6','M','S'}};
inline constexpr std::uint8_t kVersion=1;
inline constexpr std::uint8_t kChannel=0xE7;
inline constexpr std::size_t kFixedHeaderBytes=76;
inline constexpr std::size_t kMaxLogicalKeyBytes=127;
inline constexpr std::size_t kMaxFrameBytes=kFixedHeaderBytes+kMaxLogicalKeyBytes;
inline constexpr std::size_t kDigestHexBytes=64;

enum class Type:std::uint8_t { Hello=1, Reply=2 };
enum class Status:std::uint8_t { Match=0,MissingContent=1,HashMismatch=2,ProtocolMismatch=3,InvalidMessage=4,AmbiguousIdentity=5,SchemaMismatch=6 };
struct Entry { std::string logical_key,content_sha256,schema_sha256;int physical_slot=-1; };
struct Frame { Type type=Type::Hello;Status status=Status::InvalidMessage;int slot=-1;std::string logical_key,content_sha256,schema_sha256; };
struct Resolution { Status status=Status::InvalidMessage;int local_slot=-1;const Entry* entry=nullptr; };
inline bool IsHex(std::string_view s) noexcept {if(s.size()!=64)return false;for(char c:s)if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F')))return false;return true;}
// A zero digest was the pre-HF6 identity-only placeholder. It is never
// admissible as a claim of byte-equivalent mission content or schema.
inline bool RealDigest(std::string_view s) noexcept {
    if(!IsHex(s))return false;
    return s.find_first_not_of('0')!=std::string_view::npos;
}

inline bool ValidKey(std::string_view s) noexcept {if(s.empty()||s.size()>kMaxLogicalKeyBytes)return false;for(unsigned char c:s)if(c<0x21||c>0x7e)return false;return true;}
inline bool ValidSlot(int s) noexcept {return s>=3&&s<=99;}
inline int Nibble(char c) noexcept {if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;}
inline bool SameDigest(std::string_view a,std::string_view b) noexcept {
    if(!RealDigest(a)||!RealDigest(b))return false;
    for(std::size_t i=0;i<64;++i)if(Nibble(a[i])!=Nibble(b[i]))return false;
    return true;
}
inline bool HexToBytes(std::string_view s,std::uint8_t*out) noexcept {if(!out||!IsHex(s))return false;for(std::size_t i=0;i<32;++i){const int a=Nibble(s[i*2]),b=Nibble(s[i*2+1]);if(a<0||b<0)return false;out[i]=std::uint8_t((a<<4)|b);}return true;}
inline std::string BytesToHex(const std::uint8_t*p,std::size_t n){static constexpr char h[]="0123456789abcdef";if(!p)return {};std::string s(n*2,'0');for(std::size_t i=0;i<n;++i){s[i*2]=h[p[i]>>4];s[i*2+1]=h[p[i]&15];}return s;}
inline bool Decode(const void*data,std::size_t bytes,Frame&out) noexcept {
    if(!data||bytes<kFixedHeaderBytes||bytes>kMaxFrameBytes)return false;
    const auto*b=static_cast<const std::uint8_t*>(data);
    if(!std::equal(kMagic.begin(),kMagic.end(),b)||b[4]!=kVersion)return false;
    if(b[5]<1||b[5]>2||b[6]>6)return false;
    if(b[5]==std::uint8_t(Type::Hello)&&b[6]!=std::uint8_t(Status::Match))return false;
    const int slot=b[7];
    if(!ValidSlot(slot))return false;
    const std::size_t n=b[8];
    if(n==0||n>kMaxLogicalKeyBytes||bytes!=kFixedHeaderBytes+n)return false;
    for(std::size_t i=9;i<12;++i)if(b[i]!=0)return false;
    std::string key(reinterpret_cast<const char*>(b+kFixedHeaderBytes),n);
    if(!ValidKey(key))return false;
    out.type=Type(b[5]);out.status=Status(b[6]);out.slot=slot;out.logical_key=std::move(key);
    out.content_sha256=BytesToHex(b+12,32);out.schema_sha256=BytesToHex(b+44,32);
    if(!RealDigest(out.content_sha256)||!RealDigest(out.schema_sha256))return false;
    return true;
}
inline std::vector<std::uint8_t> Encode(Type type,Status status,int slot,std::string_view key,std::string_view content,std::string_view schema){
    if((type!=Type::Hello&&type!=Type::Reply)||std::uint8_t(status)>6||
       (type==Type::Hello&&status!=Status::Match)||
       !ValidSlot(slot)||!ValidKey(key)||!RealDigest(content)||!RealDigest(schema))return {};
    std::vector<std::uint8_t> out(kFixedHeaderBytes+key.size(),0);std::copy(kMagic.begin(),kMagic.end(),out.begin());out[4]=kVersion;out[5]=std::uint8_t(type);out[6]=std::uint8_t(status);out[7]=std::uint8_t(slot);out[8]=std::uint8_t(key.size());if(!HexToBytes(content,out.data()+12)||!HexToBytes(schema,out.data()+44))return {};std::copy(key.begin(),key.end(),out.begin()+kFixedHeaderBytes);return out;
}
inline int TranslatePublishedPack(int desired,bool hostOwns,bool mapValid,int hostSlot,int localSlot,int currentPack) noexcept {
    if(desired<3)return desired;
    if(hostOwns)return desired;
    if(mapValid&&ValidSlot(hostSlot)&&ValidSlot(localSlot)&&(desired==hostSlot||desired==localSlot))return localSlot;
    (void)currentPack; return -1; // caller must skip native MissionMgr publication
}
// HF14 origin-aware contract for a future native integration. The existing
// generic TranslatePublishedPack remains untouched pending a demonstrated
// mapping from each native write site to its origin. In particular, a network
// host-slot observation must never be accepted because it happens to equal the
// client local slot.
enum class PublishOrigin : std::uint8_t { NetworkUserSync, LocalRoomSelection };
inline int TranslatePublishedPackOrigin(int desired,PublishOrigin origin,bool hostOwns,
                                      bool mapValid,int hostSlot,int localSlot) noexcept {
    if(desired<0||desired>99)return -1;
    if(desired<3)return desired;
    if(hostOwns)return desired;
    if(!mapValid||!ValidSlot(hostSlot)||!ValidSlot(localSlot))return -1;
    if(origin==PublishOrigin::NetworkUserSync)
        return desired==hostSlot?localSlot:-1;
    return desired==localSlot?localSlot:-1;
}
inline int TranslateLocalPublishedPack(int desired,bool hostOwns,bool pendingLocalCreateProof,
                                      bool mapValid,int hostSlot,int localSlot) noexcept {
    if(desired<0||desired>99)return -1;
    if(desired<3)return desired;
    if(hostOwns)return desired;
    // During local room creation the selected MissionPack is committed before
    // HUiRoom reaches the durable host-confirmation seam. The exact staged
    // create-pack value is therefore a narrow local-host provenance proof.
    // Joined clients never receive this proof and remain fail-closed.
    if(pendingLocalCreateProof)return desired;
    return TranslatePublishedPackOrigin(desired,PublishOrigin::LocalRoomSelection,false,mapValid,hostSlot,localSlot);
}
inline Resolution Resolve(const Frame&hello,const std::vector<Entry>&catalog) noexcept {
    Resolution r;if(hello.type!=Type::Hello||!ValidKey(hello.logical_key)||!RealDigest(hello.content_sha256)||!RealDigest(hello.schema_sha256)||!ValidSlot(hello.slot)){r.status=Status::InvalidMessage;return r;}
    const Entry*found=nullptr;for(const auto&e:catalog)if(e.logical_key==hello.logical_key){if(found){r.status=Status::AmbiguousIdentity;return r;}found=&e;}if(!found){r.status=Status::MissingContent;return r;}r.entry=found;r.local_slot=found->physical_slot;if(!ValidSlot(found->physical_slot)||!RealDigest(found->content_sha256)||!RealDigest(found->schema_sha256)){r.status=Status::InvalidMessage;return r;}if(!std::equal(hello.schema_sha256.begin(),hello.schema_sha256.end(),found->schema_sha256.begin(),[](unsigned char a,unsigned char b){return Nibble(char(a))==Nibble(char(b)); })){r.status=Status::SchemaMismatch;return r;}if(!std::equal(hello.content_sha256.begin(),hello.content_sha256.end(),found->content_sha256.begin(),[](unsigned char a,unsigned char b){return Nibble(char(a))==Nibble(char(b)); })){r.status=Status::HashMismatch;return r;}r.status=Status::Match;return r;
}
// Parse is deliberately lossless for historical mixed pre-HF6 session catalog
// evidence. RealDigest is required at transmission / verification boundaries.
// Do not reject all legacy slots because one historical imported bundle has
// a placeholder digest.
inline bool ParseCatalog(std::string_view text,std::vector<Entry>&out){
    out.clear();
    std::string schema;bool sawHeader=false,sawSchema=false,sawEof=false;std::size_t pos=0;
    while(pos<=text.size()){
        auto e=text.find('\n',pos);if(e==std::string_view::npos)e=text.size();auto line=text.substr(pos,e-pos);if(!line.empty()&&line.back()=='\r')line.remove_suffix(1);
        pos=e<text.size()?e+1:text.size()+1;
        if(!sawHeader){if(line!="EDF6ML_SESSION_CONTENT_V1")return false;sawHeader=true;continue;}
        if(sawEof){if(!line.empty())return false;continue;}
        if(line.rfind("#schema_sha256\t",0)==0){if(sawSchema)return false;schema=std::string(line.substr(15));if(!IsHex(schema))return false;sawSchema=true;continue;}
        if(line.empty()||line[0]=='#')continue;
        if(line=="EOF"){sawEof=true;continue;}
        if(!sawSchema)return false;
        auto a=line.find('\t'),b=a==std::string_view::npos?a:line.find('\t',a+1);if(a==std::string_view::npos||b==std::string_view::npos||line.find('\t',b+1)!=std::string_view::npos)return false;
        Entry r;r.logical_key=std::string(line.substr(0,a));r.content_sha256=std::string(line.substr(a+1,b-a-1));r.schema_sha256=schema;int slot=0;auto sv=line.substr(b+1);if(sv.empty()||sv.size()>2)return false;
        for(char c:sv){if(c<'0'||c>'9')return false;slot=slot*10+(c-'0');}
        r.physical_slot=slot;if(!ValidKey(r.logical_key)||!IsHex(r.content_sha256)||!ValidSlot(r.physical_slot))return false;
        for(const auto& prior:out)if(prior.physical_slot==r.physical_slot)return false;
        out.push_back(std::move(r));
    }
    if(!sawHeader||!sawSchema||!sawEof)return false;
    std::sort(out.begin(),out.end(),[](const Entry&a,const Entry&b){return a.logical_key<b.logical_key;});
    for(std::size_t i=1;i<out.size();++i)if(out[i-1].logical_key==out[i].logical_key)return false;
    return true;
}
inline const char* StatusName(Status s) noexcept {switch(s){case Status::Match:return "MATCH";case Status::MissingContent:return "MISSING_CONTENT";case Status::HashMismatch:return "HASH_MISMATCH";case Status::ProtocolMismatch:return "PROTOCOL_MISMATCH";case Status::InvalidMessage:return "INVALID_MESSAGE";case Status::AmbiguousIdentity:return "AMBIGUOUS_IDENTITY";case Status::SchemaMismatch:return "SCHEMA_MISMATCH";}return "INVALID_MESSAGE";}
}
