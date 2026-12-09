#pragma once
// HF20 thin bridge from the proven Room/service native layout to HF19's
// pointer-free RuntimeBridge state. The caller supplies owner text and a
// monotonic room epoch; all native pointers are consumed synchronously here.
#include "session_v3_room_adapter.hpp"
#include "session_v3_runtime_bridge.hpp"
#include <string_view>

namespace edf6ml::sessionv3::nativeadapter {
inline bool BuildNativeValues(NativeValues& out,const void* room,
                              std::uint64_t roomEpoch,std::string_view owner) {
    out=NativeValues{};
    roomadapter::StableValues v{};
    if(!roomadapter::CaptureFromRoom(v,room,roomEpoch,owner)) return false;
    out.room_epoch=roomEpoch;
    out.owner=std::string(owner);
    out.room_sha256=v.room_sha256.data();
    out.lobby_query=v.lobby_query;
    out.outbound=v.outbound;
    return sessionrt::RealDigest(out.room_sha256)&&
           CanUse(out.lobby_query,roomEpoch,owner)&&CanUse(out.outbound,roomEpoch,owner);
}
inline bool Observe(RuntimeBridge& bridge,const void* room,
                    std::uint64_t roomEpoch,std::string_view owner) {
    NativeValues v{};
    return BuildNativeValues(v,room,roomEpoch,owner)&&bridge.observe(std::move(v));
}
} // namespace edf6ml::sessionv3::nativeadapter
