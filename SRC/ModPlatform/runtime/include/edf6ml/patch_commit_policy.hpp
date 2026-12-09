#pragma once
namespace edf6ml::patchpolicy {
struct Decision { bool commit_globals{}; bool commit_scoped{}; };
constexpr Decision decide(bool globals_prepared,bool scoped_prepared,bool scoped_collision_free) noexcept {
    return {globals_prepared, globals_prepared && scoped_prepared && scoped_collision_free};
}
}
