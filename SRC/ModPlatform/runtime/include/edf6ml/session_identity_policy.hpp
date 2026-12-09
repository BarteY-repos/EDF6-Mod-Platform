#pragma once
// Authored identity is bundle_id@version/pack_id. The active V3 runtime
// requires matching content digests; the earlier logical-only policy remains
// representable for historical transcripts. Loose content is content-addressed.
#include "session_runtime.hpp"
#include <string_view>

namespace edf6ml::sessionrt::identity {

enum class AuthoredAdmissionPolicy : unsigned char {
    AuthorityV5LogicalIdentity,
    StrictByteEquality
};

inline constexpr std::string_view kLegacyLoosePrefix="legacy.loose/";

inline bool IsLegacyLoose(std::string_view logicalKey) noexcept {
    return logicalKey.rfind(kLegacyLoosePrefix,0)==0;
}

inline bool LegacyLooseIdentityBindsDigest(std::string_view logicalKey,
                                          std::string_view contentSha) noexcept {
    if(!IsLegacyLoose(logicalKey)||!RealDigest(contentSha))return false;
    const auto suffix=logicalKey.substr(kLegacyLoosePrefix.size());
    return suffix.size()==kDigestHexBytes&&SameDigest(suffix,contentSha);
}

// Schema is a loader/generation compatibility boundary, not authored payload
// identity. It remains strict under both policies. Content digests remain real
// and transported under V5 mode for diagnostics/source-bridge evidence, but
// equality is not an authored MissionBundle admission gate.
inline bool Compatible(std::string_view localLogical,
                       std::string_view localContent,
                       std::string_view localSchema,
                       std::string_view remoteLogical,
                       std::string_view remoteContent,
                       std::string_view remoteSchema,
                       AuthoredAdmissionPolicy policy) noexcept {
    if(!ValidKey(localLogical)||!ValidKey(remoteLogical)||localLogical!=remoteLogical||
       !RealDigest(localContent)||!RealDigest(remoteContent)||
       !SameDigest(localSchema,remoteSchema))return false;

    if(IsLegacyLoose(localLogical)){
        // MP-06: anonymous loose identity is content-addressed. Never apply the
        // authored V5 relaxation to legacy.loose/<digest>.
        return LegacyLooseIdentityBindsDigest(localLogical,localContent)&&
               LegacyLooseIdentityBindsDigest(remoteLogical,remoteContent)&&
               SameDigest(localContent,remoteContent);
    }
    return policy==AuthoredAdmissionPolicy::AuthorityV5LogicalIdentity ||
           SameDigest(localContent,remoteContent);
}

} // namespace edf6ml::sessionrt::identity
