#include "OrderService.hpp"
#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <utility>

namespace ops {
const Role OrderService::trustedTestRole_ = Role::Admin;
namespace {
// ASCII case folding is sufficient for the demo search. Unicode collation
// needs an appropriate library; casting avoids signed-char cctype UB.
std::string lower(std::string value) {
    for (char& c : value)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return value;
}
}

// Enforce validation in the service, not only in browser widgets.
std::string OrderService::validate(std::string text, std::string_view field) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        throw std::invalid_argument(std::string(field) + " is required.");
    text = text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
    if (text.size() > 160)
        throw std::invalid_argument(std::string(field) + " exceeds 160 UTF-8 bytes.");
    return text;
}

// Fail explicitly when a stale selection refers to a removed order.
WorkOrder OrderService::require(Id id, std::optional<int> expected) const {
    auto order = repo_.find(id);
    if (!order) throw ConflictError();
    if (expected && order->version != *expected) throw ConflictError();
    return *order;
}

// Validate both fields before changing storage. Move owned strings into the value.
WorkOrder OrderService::create(std::string title, std::string customer, Id customerId, Id employeeId) {
    requirePermission(role_, Permission::Orders);
    WorkOrder order;
    order.title = validate(std::move(title), "Title");
    order.customer = validate(std::move(customer), "Customer");
    order.customerId = customerId;
    order.employeeId = employeeId;
    return repo_.insert(std::move(order));
}

// Completed orders are immutable in this demo's business policy.
void OrderService::edit(Id id, std::string title, std::string customer, std::optional<int> expected,
                        Id customerId, Id employeeId) {
    requirePermission(role_, Permission::Orders);
    auto order = require(id, expected);
    if (order.status == Status::Completed)
        throw std::invalid_argument("Completed orders cannot be edited.");
    order.title = validate(std::move(title), "Title");
    order.customer = validate(std::move(customer), "Customer");
    order.customerId = customerId;
    order.employeeId = employeeId;
    if (!repo_.replace(order)) throw ConflictError();
}

// Explicit state machine: Pending -> Active -> Completed, never backwards.
void OrderService::advance(Id id, std::optional<int> expected) {
    requirePermission(role_, Permission::Orders);
    auto order = require(id, expected);
    switch (order.status) {
        case Status::Pending: order.status = Status::Active; break;
        case Status::Active: order.status = Status::Completed; break;
        case Status::Completed:
            throw std::invalid_argument("Order is already completed.");
    }
    if (!repo_.replace(order)) throw ConflictError();
}

// Only pending work can be deleted; preserve active/completed work history.
void OrderService::remove(Id id, std::optional<int> expected) {
    requirePermission(role_, Permission::Orders);
    const auto order = require(id, expected);
    if (order.status != Status::Pending)
        throw std::invalid_argument("Only pending orders can be deleted.");
    if (!repo_.erase(id, order.version)) throw ConflictError();
}

// Return a value snapshot instead of exposing mutable repository internals.
std::optional<WorkOrder> OrderService::find(Id id) const { requirePermission(role_, Permission::Read); return repo_.find(id); }

// Filter a snapshot and sort with a strict ordering. O(n log n) in the worst
// case; Pass 2 will push filtering and pagination down to SQL where suitable.
// The service passes query intent to storage. The Dbo override executes SQL;
// this default is only for the portable memory implementation.
std::vector<WorkOrder> OrderService::list(std::string search,
                                         std::optional<Status> filter, Sort sort, int limit, int offset) const {
    requirePermission(role_, Permission::Read);
    if (limit < 0 || offset < 0) throw std::invalid_argument("Invalid page");
    return repo_.list(std::move(search), filter, sort, limit, offset);
}

std::vector<WorkOrder> OrderRepository::list(std::string search,
                                         std::optional<Status> filter, Sort sort, int limit, int offset) const {
    auto rows = all();
    search = lower(std::move(search));
    std::erase_if(rows, [&](const WorkOrder& order) {
        if (filter && order.status != *filter) return true;
        return !search.empty() &&
            lower(order.title).find(search) == std::string::npos &&
            lower(order.customer).find(search) == std::string::npos &&
            std::to_string(order.id).find(search) == std::string::npos;
    });
    std::sort(rows.begin(), rows.end(), [sort](const auto& a, const auto& b) {
        if (sort == Sort::Title && a.title != b.title) return a.title < b.title;
        return sort == Sort::Newest ? a.id > b.id : a.id < b.id;
    });
    const auto start = std::min(rows.size(), static_cast<std::size_t>(offset));
    const auto remaining = rows.size() - start;
    const auto count = limit == 0 ? remaining : std::min(remaining, static_cast<std::size_t>(limit));
    return {rows.begin() + start, rows.begin() + start + count};
}

// Aggregate current state rather than storing counters that can become stale.
Counts OrderService::counts() const { requirePermission(role_, Permission::Read); return repo_.counts(); }

Counts OrderRepository::counts() const {
    Counts result;
    for (const auto& order : all()) {
        ++result.total;
        switch (order.status) {
            case Status::Pending: ++result.pending; break;
            case Status::Active: ++result.active; break;
            case Status::Completed: ++result.completed; break;
        }
    }
    return result;
}
} // namespace ops
