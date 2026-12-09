#pragma once
// HF8 pure offline integration: v2 wire + complete-roster host coordinator.
// This is intentionally NOT an installed network hook or game-start gate.
#include "session_admission.hpp"
#include "session_wire_v2.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
namespace edf6ml::admission::pipeline {
struct HostAttempt {
    Coordinator gate;
    sessionrt::v2::Message hello;
    std::string owner;
    sessionrt::identity::AuthoredAdmissionPolicy policy=
        sessionrt::identity::AuthoredAdmissionPolicy::StrictByteEquality;
    bool armed=false;

    bool begin(std::uint64_t generation,std::string host,std::string roomSha,
               Selection selection,sessionrt::identity::AuthoredAdmissionPolicy admissionPolicy,
               const std::vector<std::string>& nativePeers,
               std::uint64_t now,std::uint64_t timeoutMs) {
        if(armed||!sessionrt::IsHex(roomSha))return false;
        auto not_placeholder=[](std::string_view digest)noexcept{
            if(!sessionrt::IsHex(digest))return false;
            for(char c:digest)if(c!='0')return true;
            return false;
        };
        if(!not_placeholder(roomSha)||!not_placeholder(selection.content_sha256)||
           !not_placeholder(selection.schema_sha256))return false;
        sessionrt::v2::Message proposed;
        proposed.type=sessionrt::v2::Type::Hello;
        proposed.generation=generation;proposed.host_slot=selection.host_slot;
        proposed.room_sha256=std::move(roomSha);
        proposed.logical_key=selection.logical_key;
        proposed.content_sha256=selection.content_sha256;
        proposed.schema_sha256=selection.schema_sha256;
        if(!sessionrt::v2::Validate(proposed))return false;
        if(!gate.begin(generation,host,selection,admissionPolicy,nativePeers,now,timeoutMs))return false;
        hello=std::move(proposed);owner=std::move(host);policy=admissionPolicy;armed=true;return true;
    }
    // Native transport caller must provide EOS authenticated sender PUID.
    bool receive(std::string_view sender,const sessionrt::v2::Message& reply)noexcept {
        if(!armed||!sessionrt::v2::Validate(reply)||
           !sessionrt::v2::ReplyMatchesHello(hello,reply,policy))return false;
        Selection sel{reply.host_slot,reply.logical_key,reply.content_sha256,reply.schema_sha256};
        return gate.verified_reply(hello.generation,sender,sel,reply.local_slot,true);
    }
    bool explicit_legacy(std::string_view sender,int physicalSlot,bool userConsented)noexcept {
        if(!armed)return false;
        return gate.legacy_peer(hello.generation,sender,physicalSlot,userConsented);
    }
    Decision check(std::uint64_t now)noexcept{return gate.inspect(now);}
    void close()noexcept {gate.close();armed=false;}
};
}
