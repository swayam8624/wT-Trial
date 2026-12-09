#pragma once
#include <string>

namespace ops {
// A scoped enum prevents accidental assignment of arbitrary integers.
using Id = long long;
enum class Status : int { Pending = 0, Active = 1, Completed = 2 };
enum class Sort { Newest, Oldest, Title };

// A plain domain value: it owns its strings, has no Wt or database dependency,
// and can be copied safely across repository boundaries.
struct WorkOrder {
    Id id = 0;
    std::string title;
    std::string customer;
    Status status = Status::Pending;
    int version = 0; // Snapshot version, used for compare-and-swap writes.
    Id customerId = 0;
    Id employeeId = 0; // Zero means unassigned in the domain DTO.
    std::string employee;
};

// Return static labels; their storage outlives every caller.
inline const char* label(Status status) noexcept {
    switch (status) {
        case Status::Pending: return "Pending";
        case Status::Active: return "In progress";
        case Status::Completed: return "Completed";
    }
    return "Unknown";
}

struct Counts {
    long long total = 0;
    long long pending = 0;
    long long active = 0;
    long long completed = 0;
};
} // namespace ops
