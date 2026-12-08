#pragma once
#include <string>

namespace ops {
// A scoped enum prevents accidental assignment of arbitrary integers.
enum class Status { Pending, Active, Completed };

// A plain domain value: it owns its strings, has no Wt or database dependency,
// and can be copied safely across repository boundaries.
struct WorkOrder {
    int id = 0;
    std::string title;
    std::string customer;
    Status status = Status::Pending;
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
    int total = 0;
    int pending = 0;
    int active = 0;
    int completed = 0;
};
} // namespace ops
