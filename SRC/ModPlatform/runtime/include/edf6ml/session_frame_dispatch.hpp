#pragma once
// HF20 version dispatch contract for the shared E6MS/channel-0xE7 namespace.
// It prevents the active V1 decoder from consuming a V3 frame when the
// experimental V3 path is enabled, while preserving exact V1-only behavior
// when it is disabled.
#include "session_runtime.hpp"
#include "session_wire_v3.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace edf6ml::sessionrt::dispatch {
enum class Kind : unsigned char { Foreign, V1, V3, UnsupportedE6MS };
inline Kind Classify(const void* data,std::size_t bytes,bool v3Enabled) noexcept {
    if(!data||bytes<kMagic.size()+1) return Kind::Foreign;
    const auto* b=static_cast<const std::uint8_t*>(data);
    if(std::memcmp(b,kMagic.data(),kMagic.size())!=0) return Kind::Foreign;
    if(b[4]==sessionrt::kVersion) return Kind::V1;
    if(b[4]==sessionrt::v3::kVersion) return v3Enabled?Kind::V3:Kind::UnsupportedE6MS;
    return Kind::UnsupportedE6MS;
}
} // namespace edf6ml::sessionrt::dispatch
