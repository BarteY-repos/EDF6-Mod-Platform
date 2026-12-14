#pragma once

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "edf6ml/native_atomic_file.hpp"
#include "edf6ml/native_json.hpp"
#include "edf6ml/native_mission_bundle.hpp"
#include "edf6ml/native_package.hpp"

namespace edf6ml::core::sharedasset {
namespace fs = std::filesystem;
using missionbundle::Bundle;

inline constexpr std::string_view kFormat = "edf6ml-shared-assets-v1";
inline constexpr std::string_view kManifestName = ".edf6ml-shared-assets.json";

struct Entry {
    std::string path;
    std::string sha256;
    std::uint64_t bytes{};
    std::string object;
};

// Folded logical bundle-relative path -> entry.
using Manifest = std::map<std::string, Entry>;

struct Stats {
    std::size_t candidates{};
    std::size_t shared_groups{};
    std::size_t promoted_files{};
    std::size_t restored_files{};
    std::size_t gc_objects{};
    bool manifest_changed{};
};

inline std::string fold(std::string s) {
    for (auto& c : s) if (c >= 'A' && c <= 'Z') c = char(c + 32);
    return s;
}

inline std::string utf8(const fs::path& p) {
    const auto u = p.generic_u8string();
    return {reinterpret_cast<const char*>(u.data()), u.size()};
}

inline fs::path path_from_utf8(std::string_view s) {
    std::u8string u;
    u.reserve(s.size());
    for (const unsigned char c : s) u.push_back(static_cast<char8_t>(c));
    return fs::path(u);
}

inline fs::path store_root(const fs::path& mods) { return mods / ".edf6ml" / "shared-assets"; }
inline fs::path manifest_path(const Bundle& b) { return b.dir / path_from_utf8(kManifestName); }

// Only immutable/resource-like payloads are eligible. Mission structure, config,
// manifests, scripts and executable content stay physically owned by the bundle.
inline std::string extension_key(const fs::path& p) {
    auto ext = fold(utf8(p.extension()));
    if (ext.empty() || ext.size() > 16 || ext.front() != '.') return {};
    for (std::size_t i = 1; i < ext.size(); ++i) {
        const char c = ext[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return {};
    }
    static const std::set<std::string> excluded = {
        ".json", ".txt", ".toml", ".ini", ".cfg",
        ".xml", ".yaml", ".yml", ".md", ".dll", ".asi", ".exe", ".cmd",
        ".bat", ".ps1", ".py", ".js", ".lua", ".mml",
        // Common updater/transaction scratch files are mutable by definition and
        // must never become authoritative shared objects.
        ".tmp", ".bak", ".old", ".new", ".part", ".download", ".log", ".lock"
    };
    return excluded.count(ext) ? std::string{} : ext;
}

inline std::string object_rel(std::string_view sha, std::string_view ext) {
    if (!missionbundle::shaok(sha) || sha.size() < 2 || ext.empty())
        throw std::runtime_error("shared asset object identity invalid");
    return std::string("sha256/") + std::string(sha.substr(0, 2)) + "/" +
           std::string(sha) + std::string(ext);
}

inline fs::path object_path(const fs::path& mods, const Entry& e) {
    return store_root(mods) / path_from_utf8(e.object);
}

inline void validate_store_target(const fs::path& mods, const fs::path& p) {
    const auto root = store_root(mods);
    if (fs::exists(root) && missionbundle::linkish(root))
        throw std::runtime_error("shared asset store root link/junction/reparse refused: " + root.string());
    if (!missionbundle::within(p, root))
        throw std::runtime_error("shared asset store path escapes root: " + p.string());
}

inline Manifest load_manifest_path(const fs::path& p) {
    Manifest out;
    if (!fs::is_regular_file(p)) return out;
    const auto d = missionbundle::read_json(p);
    if (!d.is_object() || d.string_or("format") != std::string(kFormat))
        throw std::runtime_error("bad shared asset manifest: " + p.string());
    const auto* rows = d.get("entries");
    if (!rows || !rows->is_array())
        throw std::runtime_error("shared asset manifest entries missing: " + p.string());
    for (const auto& v : rows->array()) {
        if (!v.is_object()) throw std::runtime_error("shared asset manifest entry not object");
        Entry e;
        e.path = missionbundle::safe_rel(v.string_or("path"));
        e.sha256 = fold(v.string_or("sha256"));
        e.object = missionbundle::safe_rel(v.string_or("object"));
        const auto* bytes = v.get("bytes");
        if (!bytes || !bytes->is_num() || bytes->num() < 0 || bytes->num() > 9007199254740991.0)
            throw std::runtime_error("shared asset manifest bytes invalid");
        e.bytes = static_cast<std::uint64_t>(bytes->num());
        if (double(e.bytes) != bytes->num())
            throw std::runtime_error("shared asset manifest bytes not integral");
        const auto ext = extension_key(path_from_utf8(e.path));
        if (!missionbundle::shaok(e.sha256) || ext.empty() || e.object != object_rel(e.sha256, ext))
            throw std::runtime_error("shared asset manifest identity mismatch: " + e.path);
        if (!out.emplace(fold(e.path), std::move(e)).second)
            throw std::runtime_error("duplicate/case-colliding shared asset manifest path");
    }
    return out;
}

inline Manifest load_manifest(const Bundle& b) { return load_manifest_path(manifest_path(b)); }

inline std::string encode_manifest(const Manifest& manifest) {
    json::Object root;
    root["format"] = std::string(kFormat);
    json::Array rows;
    for (const auto& [_, e] : manifest) {
        json::Object row;
        row["path"] = e.path;
        row["sha256"] = e.sha256;
        row["bytes"] = double(e.bytes);
        row["object"] = e.object;
        rows.emplace_back(std::move(row));
    }
    root["entries"] = std::move(rows);
    return json::canonical(json::Value(std::move(root))) + "\n";
}

inline bool write_manifest(const Bundle& b, const Manifest& manifest) {
    const auto p = manifest_path(b);
    if (manifest.empty()) {
        std::error_code ec;
        const bool removed = fs::remove(p, ec);
        if (ec) throw std::runtime_error("cannot remove empty shared asset manifest: " + ec.message());
        return removed;
    }
    const auto text = encode_manifest(manifest);
    if (fs::is_regular_file(p) && !missionbundle::linkish(p)) {
        const auto bytes = missionbundle::read_bytes(p);
        if (std::string_view(reinterpret_cast<const char*>(bytes.data()),bytes.size()) == text) return false;
    }
    atomicfile::write(p, text);
    return true;
}

struct Root {
    fs::path abs;
    std::string rel;
};

inline std::vector<Root> roots(const Bundle& b) {
    std::vector<Root> out;
    std::set<std::string> seen;
    auto add = [&](std::string rel) {
        if (rel.empty()) return;
        rel = missionbundle::safe_rel(std::move(rel));
        const auto key = fold(rel);
        if (!seen.insert(key).second) return;
        // Keep a declared root even when it is currently empty/missing. A sole
        // surviving shared reference can then be materialized back into it.
        out.push_back({b.dir / path_from_utf8(rel), std::move(rel)});
    };
    if (!b.override_rel.empty()) add(b.override_rel);
    for (const auto& p : b.packs) {
        auto rel = p.root;
        if (!rel.empty() && rel.back() != '/') rel.push_back('/');
        rel += "override";
        add(std::move(rel));
    }
    return out;
}

inline bool under_root(std::string_view rel, const Root& root, std::string* under = nullptr) {
    const auto a = fold(std::string(rel));
    const auto b = fold(root.rel);
    if (a == b) {
        if (under) *under = "";
        return true;
    }
    if (a.size() <= b.size() || a.compare(0, b.size(), b) != 0 || a[b.size()] != '/') return false;
    if (under) *under = std::string(rel.substr(b.size() + 1));
    return true;
}

inline bool eligible_manifest_path(std::string_view rel, const std::vector<Root>& roots_) {
    if (extension_key(path_from_utf8(rel)).empty()) return false;
    for (const auto& root : roots_) if (under_root(rel, root)) return true;
    return false;
}

inline void verify_object_quick(const fs::path& mods, const Entry& e) {
    const auto p = object_path(mods, e);
    validate_store_target(mods, p);
    std::error_code ec;
    if (!fs::is_regular_file(p, ec) || ec)
        throw std::runtime_error("shared asset object missing: " + e.object);
    if (missionbundle::linkish(p) || !missionbundle::within(p, store_root(mods)))
        throw std::runtime_error("shared asset object link/junction/escape refused: " + e.object);
    const auto n = fs::file_size(p, ec);
    if (ec || n != e.bytes)
        throw std::runtime_error("shared asset object size mismatch: " + e.object);
}

inline std::vector<std::string> live_object_paths(const fs::path& mods) {
    std::vector<std::string> out;
    const auto root = mods / "MissionBundles";
    if (!fs::is_directory(root)) return out;
    if (missionbundle::linkish(root))
        throw std::runtime_error("shared asset MissionBundles root link/junction refused");
    std::set<std::string> checked;
    for (const auto& dir : fs::directory_iterator(root)) {
        if (!dir.is_directory() || dir.path().filename() == "_runtime") continue;
        if (missionbundle::linkish(dir.path()) || !missionbundle::within(dir.path(), root))
            throw std::runtime_error("shared asset manifest owner link/junction/escape refused: " + dir.path().string());
        const auto p = dir.path() / path_from_utf8(kManifestName);
        if (!fs::exists(p)) continue;
        if (!fs::is_regular_file(p) || missionbundle::linkish(p))
            throw std::runtime_error("shared asset manifest path unsafe: " + p.string());
        const auto manifest = load_manifest_path(p);
        for (const auto& [_, entry] : manifest) {
            if (!checked.insert(fold(entry.object)).second) continue;
            verify_object_quick(mods, entry);
            out.push_back(std::string(".edf6ml/shared-assets/") + entry.object);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

inline void validate_refs_quick(const fs::path& mods) {
    (void)live_object_paths(mods);
}

inline void copy_verified_atomic(const fs::path& src, const fs::path& dst,
                                 std::string_view sha, std::uint64_t bytes) {
    if (fs::exists(dst) && missionbundle::linkish(dst))
        throw std::runtime_error("shared asset destination link/junction refused: " + dst.string());
    std::error_code ec;
    if (fs::is_regular_file(dst, ec) && !ec &&
        fs::file_size(dst) == bytes && package::sha_file(dst) == sha) return;
    // A valid physical owner can repair a damaged/stale canonical object. The
    // physical candidate was hashed before this point, and the temp copy is
    // verified again before atomic replacement.
    fs::create_directories(dst.parent_path());
    auto tmp = dst;
    tmp += L".tmp";
    fs::remove(tmp, ec);
    fs::copy_file(src, tmp, fs::copy_options::overwrite_existing, ec);
    if (ec) throw std::runtime_error("shared asset copy failed: " + ec.message());
    if (fs::file_size(tmp) != bytes || package::sha_file(tmp) != sha) {
        fs::remove(tmp, ec);
        throw std::runtime_error("shared asset copied object verification failed");
    }
    atomicfile::durable_flush(tmp);
    atomicfile::replace(tmp, dst);
}

inline void restore_verified_atomic(const fs::path& src, const fs::path& dst,
                                    std::string_view sha, std::uint64_t bytes) {
    if (fs::exists(dst)) {
        std::error_code ec;
        if (!fs::is_regular_file(dst, ec) || ec || missionbundle::linkish(dst))
            throw std::runtime_error("shared asset restore destination exists with unsafe type: " + dst.string());
        const auto n = fs::file_size(dst, ec);
        if (ec || n != bytes || package::sha_file(dst) != sha)
            throw std::runtime_error("shared asset restore destination unexpectedly differs: " + dst.string());
        return;
    }
    fs::create_directories(dst.parent_path());
    std::error_code ec;
    auto tmp = dst;
    tmp += L".edf6ml-restore.tmp";
    fs::remove(tmp, ec);
    fs::copy_file(src, tmp, fs::copy_options::overwrite_existing, ec);
    if (ec) throw std::runtime_error("shared asset restore copy failed: " + ec.message());
    if (fs::file_size(tmp) != bytes || package::sha_file(tmp) != sha) {
        fs::remove(tmp, ec);
        throw std::runtime_error("shared asset restore verification failed");
    }
    atomicfile::durable_flush(tmp);
    atomicfile::install_new(tmp, dst);
}

struct Ref {
    const Bundle* bundle{};
    std::string rel;
    std::string key;
    std::string sha;
    std::string ext;
    std::string object;
    std::uint64_t bytes{};
    fs::path physical;
    bool has_physical{};
};

inline void verify_physical_unchanged(const Ref& ref) {
    std::error_code ec;
    if (!fs::is_regular_file(ref.physical, ec) || ec || missionbundle::linkish(ref.physical))
        throw std::runtime_error("promoted shared asset source changed type before removal: " + ref.physical.string());
    const auto current_bytes = fs::file_size(ref.physical, ec);
    if (ec || current_bytes != ref.bytes || package::sha_file(ref.physical) != ref.sha)
        throw std::runtime_error("promoted shared asset source changed before removal: " + ref.physical.string());
}

inline Stats reconcile(const fs::path& mods, const std::vector<Bundle>& bundles,
                       const snapshot::FileIndex* index = nullptr, usn::Index* changes = nullptr) {
    struct BundleState {
        const Bundle* bundle{};
        std::vector<Root> roots;
        Manifest old_manifest;
        Manifest target_manifest;
        std::set<std::string> physical_paths;
    };

    Stats stats;
    std::vector<BundleState> states;
    states.reserve(bundles.size());
    std::map<std::string, std::size_t> by_folder;
    for (const auto& bundle : bundles) {
        BundleState state;
        state.bundle = &bundle;
        state.roots = roots(bundle);
        state.old_manifest = load_manifest(bundle);
        if (!by_folder.emplace(fold(bundle.folder), states.size()).second)
            throw std::runtime_error("case-colliding MissionBundle folder names in shared asset state");
        states.push_back(std::move(state));
    }

    std::vector<Ref> refs;
    std::map<std::string, std::vector<std::size_t>> groups;
    auto add_ref = [&](Ref ref) {
        ref.key = ref.sha + "|" + ref.ext;
        groups[ref.key].push_back(refs.size());
        refs.push_back(std::move(ref));
        ++stats.candidates;
    };

    for (auto& state : states) {
        // A newly materialized physical file always wins over a stale platform
        // reference. This is what makes ordinary bundle updaters work naturally.
        for (const auto& root : state.roots) {
            if (!fs::is_directory(root.abs)) continue;
            for (auto it = fs::recursive_directory_iterator(root.abs);
                 it != fs::recursive_directory_iterator(); ++it) {
                if (missionbundle::linkish(it->path()))
                    throw std::runtime_error("shared asset candidate link/junction refused: " + it->path().string());
                if (!it->is_regular_file()) continue;
                const auto ext = extension_key(it->path());
                if (ext.empty()) continue;
                const auto rel = missionbundle::safe_rel(utf8(fs::relative(it->path(), state.bundle->dir)));
                const auto rel_key = fold(rel);
                if (!state.physical_paths.insert(rel_key).second) continue;
                const auto bytes = fs::file_size(it->path());
                // Group by the initial scan. Copy checks and the check immediately
                // before deleting a duplicate always read the physical bytes again.
                const auto sha = index ? index->digest(it->path()) : package::sha_file(it->path());
                add_ref({state.bundle, rel, {}, sha, ext, object_rel(sha, ext), bytes, it->path(), true});
            }
        }

        for (const auto& [key, entry] : state.old_manifest) {
            if (state.physical_paths.count(key)) continue;
            // If the bundle layout no longer declares this location, the updated
            // bundle has dropped ownership of the old platform reference.
            if (!eligible_manifest_path(entry.path, state.roots)) continue;
            verify_object_quick(mods, entry);
            const auto ext = extension_key(path_from_utf8(entry.path));
            add_ref({state.bundle, entry.path, {}, entry.sha256, ext, entry.object,
                     entry.bytes, {}, false});
        }
    }

    std::set<std::string> shared_keys;
    for (const auto& [key, idxs] : groups) {
        std::set<std::string> owners;
        for (const auto i : idxs) owners.insert(fold(refs[i].bundle->folder));
        if (owners.size() >= 2) shared_keys.insert(key);
    }
    stats.shared_groups = shared_keys.size();

    // 1. Establish canonical objects first. No source file is removed yet.
    for (const auto& key : shared_keys) {
        const auto& idxs = groups.at(key);
        const Ref* source = nullptr;
        for (const auto i : idxs) {
            if (refs[i].has_physical) { source = &refs[i]; break; }
        }
        const auto& sample = refs[idxs.front()];
        const auto dst = store_root(mods) / path_from_utf8(sample.object);
        validate_store_target(mods, dst);
        if (source) {
            copy_verified_atomic(source->physical, dst, sample.sha, sample.bytes);
        } else {
            verify_object_quick(mods, Entry{sample.rel, sample.sha, sample.bytes, sample.object});
            const auto sha = changes && sample.bytes >= usn::min_bytes
                ? changes->digest(dst, sample.bytes) : package::sha_file(dst);
            if (sha != sample.sha)
                throw std::runtime_error("shared asset canonical object hash mismatch: " + sample.object);
        }
    }

    // 2. Groups with only one surviving bundle owner stop being shared. Restore
    // any manifest-backed paths before dropping their references.
    for (const auto& [key, idxs] : groups) {
        if (shared_keys.count(key)) continue;
        for (const auto i : idxs) {
            const auto& ref = refs[i];
            if (ref.has_physical) continue;
            restore_verified_atomic(store_root(mods) / path_from_utf8(ref.object),
                                    ref.bundle->dir / path_from_utf8(ref.rel),
                                    ref.sha, ref.bytes);
            ++stats.restored_files;
        }
    }

    // 3. Publish new manifests atomically. From this point shared objects are the
    // authoritative bytes for every referenced logical path.
    for (auto& state : states) state.target_manifest.clear();
    for (const auto& key : shared_keys) {
        for (const auto i : groups.at(key)) {
            const auto& ref = refs[i];
            const auto state_it = by_folder.find(fold(ref.bundle->folder));
            if (state_it == by_folder.end()) throw std::runtime_error("shared asset bundle state lost");
            auto& target = states[state_it->second].target_manifest;
            target[fold(ref.rel)] = Entry{ref.rel, ref.sha, ref.bytes, ref.object};
        }
    }
    for (auto& state : states)
        if (write_manifest(*state.bundle, state.target_manifest)) stats.manifest_changed = true;

    // 4. Only after every manifest has been published may physical duplicates be
    // removed. A crash before this phase leaves redundant, but recoverable bytes.
    for (const auto& key : shared_keys) {
        for (const auto i : groups.at(key)) {
            const auto& ref = refs[i];
            if (!ref.has_physical) continue;
            // Revalidate the exact bytes immediately before destructive removal.
            // A bundle updater/editor may have replaced this file after the initial
            // scan/hash and after the shared object + manifests were published. In
            // that case the new physical bytes are authoritative on the next pass;
            // never delete them as though they were the old duplicate.
            verify_physical_unchanged(ref);
            std::error_code ec;
            fs::remove(ref.physical, ec);
            if (ec) throw std::runtime_error("cannot remove promoted shared asset source: " + ec.message());
            ++stats.promoted_files;
        }
    }

    // 5. Mark/sweep. Every manifest still physically present under MissionBundles
    // is a root, even if its bundle.json is temporarily missing/invalid and the
    // folder was not part of this discovered bundle set. This prevents a launch
    // during an interrupted/manual bundle update from collecting the only bytes
    // still referenced by that on-disk bundle. A fully removed bundle has no
    // manifest and therefore contributes no GC root.
    std::set<std::string> live;
    const auto bundle_root = mods / "MissionBundles";
    if (fs::is_directory(bundle_root)) {
        if (missionbundle::linkish(bundle_root))
            throw std::runtime_error("shared asset GC MissionBundles root link/junction refused");
        for (const auto& dir : fs::directory_iterator(bundle_root)) {
            if (!dir.is_directory() || dir.path().filename() == "_runtime") continue;
            if (missionbundle::linkish(dir.path()) || !missionbundle::within(dir.path(), bundle_root))
                throw std::runtime_error("shared asset GC manifest owner link/junction/escape refused: " + dir.path().string());
            const auto mp = dir.path() / path_from_utf8(kManifestName);
            if (!fs::exists(mp)) continue;
            if (!fs::is_regular_file(mp) || missionbundle::linkish(mp))
                throw std::runtime_error("shared asset GC manifest path unsafe: " + mp.string());
            const auto manifest = load_manifest_path(mp);
            for (const auto& [_, entry] : manifest) {
                verify_object_quick(mods, entry);
                live.insert(fold(entry.object));
            }
        }
    }

    const auto shared_root = store_root(mods);
    if (fs::is_directory(shared_root)) {
        if (missionbundle::linkish(shared_root))
            throw std::runtime_error("shared asset GC store root link/junction refused");
        std::vector<fs::path> dirs, garbage;
        std::vector<bool> garbage_temp;
        for (auto it = fs::recursive_directory_iterator(shared_root);
             it != fs::recursive_directory_iterator(); ++it) {
            if (missionbundle::linkish(it->path()) || !missionbundle::within(it->path(), shared_root))
                throw std::runtime_error("shared asset GC link/junction/escape refused: " + it->path().string());
            if (it->is_directory()) {
                dirs.push_back(it->path());
                continue;
            }
            if (!it->is_regular_file()) continue;
            const auto rel = missionbundle::safe_rel(utf8(fs::relative(it->path(), shared_root)));
            const auto folded = fold(rel);
            const bool temp = folded.ends_with(".tmp");
            if (temp || !live.count(folded)) {
                garbage.push_back(it->path());
                garbage_temp.push_back(temp);
            }
        }
        // Do not mutate a directory while it is being enumerated. This matters on
        // removable/exFAT-style filesystems as well as NTFS.
        for (std::size_t i = 0; i < garbage.size(); ++i) {
            std::error_code ec;
            fs::remove(garbage[i], ec);
            if (ec) throw std::runtime_error("shared asset GC remove failed: " + ec.message());
            if (!garbage_temp[i]) ++stats.gc_objects;
        }
        std::sort(dirs.begin(), dirs.end(), [](const fs::path& a, const fs::path& b) {
            return a.native().size() > b.native().size();
        });
        for (const auto& dir : dirs) {
            std::error_code ec;
            fs::remove(dir, ec); // Non-empty dirs intentionally remain.
        }
    }
    return stats;
}

inline fs::path resolve(const fs::path& mods, const Bundle& bundle, std::string_view rel) {
    const auto manifest = load_manifest(bundle);
    const auto it = manifest.find(fold(std::string(rel)));
    if (it == manifest.end()) return {};
    verify_object_quick(mods, it->second);
    return fs::absolute(object_path(mods, it->second));
}

} // namespace edf6ml::core::sharedasset
