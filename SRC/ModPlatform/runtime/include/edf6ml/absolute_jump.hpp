#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
namespace edf6ml::runtime {
template<std::size_t N>
inline std::array<std::uint8_t,N> BuildAbsoluteIndirectJump(std::uintptr_t target) noexcept {
    static_assert(N>=14);
    std::array<std::uint8_t,N> out{};
    out.fill(0x90);
    out[0]=0xff; out[1]=0x25;
    out[2]=out[3]=out[4]=out[5]=0x00;
    std::memcpy(out.data()+6,&target,sizeof(target));
    return out;
}
}
