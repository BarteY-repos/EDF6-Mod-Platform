#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include "../hook_transaction.hpp"
namespace mppp::hook {
using Transaction=edf6ml::hook::Transaction;
inline bool ApplyAbsoluteJump(Transaction& tx, void* addr, std::uintptr_t target, std::size_t span) noexcept {
    if (!addr || span < 14 || span > 64) return false;
    std::array<std::uint8_t,64> p{};
    p.fill(0x90);
    p[0]=0xff; p[1]=0x25; p[2]=p[3]=p[4]=p[5]=0;
    std::memcpy(p.data()+6,&target,sizeof(target));
    return tx.Apply(addr,p.data(),span);
}
}
