#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace edf6ml::legacy {

struct PluginVersionParts { std::uint16_t build, patch, minor, major; };
union PluginVersion {
    PluginVersionParts parts;
    std::uint64_t raw;
};
static_assert(sizeof(PluginVersion)==8);

struct PluginInfo {
    static constexpr unsigned long MaxInfoVer = 1;
    std::uint32_t infoVersion;
    const char* name;
    PluginVersion version;
};
static_assert(sizeof(PluginInfo)==24, "BlueAmulet PluginInfo x64 ABI must remain 24 bytes");

struct ModuleApi {
    // Opaque module handle for the portable core.
    void* module{};
    // Simulated exports. Windows wrapper fills these via GetProcAddress.
    bool (*eml6_load)(PluginInfo*){};
    void (*initialize_asi)(){};
};

struct HostEvent {
    std::string kind;
    std::string path;
    std::string detail;
};

struct LoadedModule {
    std::string path;
    void* module{};
    PluginInfo info{};
    bool is_asi{};
};

struct HostCallbacks {
    void* ctx{};
    ModuleApi (*load_module)(void* ctx, const std::string& path){};
    void (*free_module)(void* ctx, void* module){};
};

class LegacyPluginHostCore {
public:
    explicit LegacyPluginHostCore(HostCallbacks cb): cb_(cb) {}

    // Mirrors BlueAmulet v1.0.10's per-file decision tree. `asi=true` means the
    // file came from one of the ASI search passes. Discovery order is supplied
    // by the Windows wrapper and must NOT be sorted for flat legacy directories.
    bool LoadOne(const std::string& path, bool asi);
    void UnloadAll();

    const std::vector<LoadedModule>& loaded() const noexcept { return loaded_; }
    const std::vector<HostEvent>& events() const noexcept { return events_; }

private:
    HostCallbacks cb_{};
    std::vector<LoadedModule> loaded_;
    std::vector<HostEvent> events_;
    void Event(std::string kind, const std::string& path, std::string detail="");
};

inline void LegacyPluginHostCore::Event(std::string kind, const std::string& path, std::string detail) {
    events_.push_back({std::move(kind), path, std::move(detail)});
}

inline bool LegacyPluginHostCore::LoadOne(const std::string& path, bool asi) {
    if (!cb_.load_module || !cb_.free_module) { Event("host-error", path, "callbacks"); return false; }
    ModuleApi api = cb_.load_module(cb_.ctx, path);
    if (!api.module) { Event("load-failed", path); return false; }
    Event("module-loaded", path, asi ? "asi" : "plugin");

    bool unload = false;
    PluginInfo info{};
    info.infoVersion = 0;

    if (api.eml6_load) {
        Event("eml6-call", path);
        if (api.eml6_load(&info)) {
            if (info.infoVersion == 0) {
                Event("invalid-plugin-info", path, "infoVersion=0"); unload = true;
            } else if (info.name == nullptr) {
                Event("invalid-plugin-info", path, "name=null"); unload = true;
            } else if (info.infoVersion > PluginInfo::MaxInfoVer) {
                Event("invalid-plugin-info", path, "unsupported-infoVersion"); unload = true;
            } else {
                LoadedModule lm{}; lm.path=path; lm.module=api.module; lm.info=info; lm.is_asi=asi;
                loaded_.push_back(lm);
                Event("retained-plugin", path, info.name ? info.name : "");
            }
        } else {
            // Exact legacy behavior: false means unload. Patcher relies on this.
            Event("plugin-returned-false", path); unload = true;
        }
    } else if (asi) {
        // Exact v1.0.10 behavior: ASI without EML6_Load optionally receives
        // InitializeASI. Even if InitializeASI is absent, the module remains loaded.
        if (api.initialize_asi) { Event("asi-init-call", path); api.initialize_asi(); }
        LoadedModule lm{}; lm.path=path; lm.module=api.module; lm.is_asi=true;
        loaded_.push_back(lm);
        Event("retained-asi", path, api.initialize_asi ? "InitializeASI" : "DllMain-only");
    } else {
        Event("missing-eml6-load", path); unload = true;
    }

    if (unload) {
        cb_.free_module(cb_.ctx, api.module);
        Event("module-unloaded", path);
        return false;
    }
    return true;
}

inline void LegacyPluginHostCore::UnloadAll() {
    // Legacy EDFModLoader unloads retained plugins at process detach. Preserve
    // insertion order rather than inventing reverse-order semantics.
    for (auto& m : loaded_) {
        cb_.free_module(cb_.ctx, m.module);
        Event("module-unloaded-detach", m.path);
    }
    loaded_.clear();
}

} // namespace edf6ml::legacy
