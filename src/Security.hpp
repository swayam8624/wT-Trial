#pragma once
#include <chrono>
#include <map>
#include <mutex>
#include <optional>
#include <string>
namespace ops {
enum class Role { Anonymous, Viewer, Manager, Admin };
enum class Permission { Read, Orders, Inventory, Directory };
constexpr bool allowed(Role r, Permission p) noexcept {
    return r!=Role::Anonymous && (p==Permission::Read || r==Role::Admin ||
        (r==Role::Manager && (p==Permission::Orders || p==Permission::Inventory)));
}
void requirePermission(Role,Permission);
const char* roleName(Role) noexcept;
struct Identity { std::string name; Role role; };
// Immutable provisioned accounts; mutex protects bounded process-wide throttling.
class Credentials {
    struct Account { Role role; std::string salt, hash; };
    std::map<std::string,Account> accounts_;
    std::mutex mutex_;
    using Clock=std::chrono::steady_clock;
    struct Attempts { unsigned count=0; Clock::time_point since{}; };
    std::map<std::string,Attempts> attempts_;
    Attempts global_;
    std::string dummy_;
    bool admit(const std::string&);
public:
    explicit Credentials(const std::string& path);
    std::optional<Identity> authenticate(const std::string&,const std::string&);
};
}
