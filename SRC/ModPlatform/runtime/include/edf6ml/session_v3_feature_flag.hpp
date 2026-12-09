#pragma once
#include <string_view>
namespace edf6ml::sessionv3 {
// Product default is OFF until Windows/two-PC qualification. Unknown values
// fail closed. Experimental V3 requires content parity; legacy.loose identities
// remain content-addressed.
inline bool ParseExperimentalFlag(std::string_view s) noexcept {
    return s=="1"||s=="true"||s=="on"||s=="yes"||s=="enabled";
}
inline bool ProductExperimentalDefault() noexcept { return false; }
} // namespace edf6ml::sessionv3
