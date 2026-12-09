#pragma once
#include "WorkOrder.hpp"
#include <map>
#include <optional>
#include <vector>
#include <limits>
#include <stdexcept>
#include <utility>
#include <string_view>
#include <mutex>

namespace ops {
// Persistence contract. The virtual destructor permits destruction via the base
// pointer; returned values are snapshots, not aliases into repository storage.
class ConflictError : public std::invalid_argument {
public:
    ConflictError() : std::invalid_argument("Record changed or was removed. Reload and reapply your edits.") {}
};

class OrderRepository {
public:
    virtual ~OrderRepository() = default;
    virtual WorkOrder insert(WorkOrder order) = 0;
    virtual std::optional<WorkOrder> find(Id id) const = 0;
    virtual std::vector<WorkOrder> all() const = 0;
    virtual bool replace(const WorkOrder& order) = 0;
    // Both writes compare the expected version atomically; false means conflict.
    virtual bool erase(Id id, int version) = 0;
    virtual std::vector<WorkOrder> list(std::string search, std::optional<Status> filter,
                                        Sort sort, int limit, int offset) const;
    virtual Counts counts() const;
};

// Portable in-memory implementation retained for tests. The mutex protects
// each operation and the version comparison prevents lost read-modify-writes.
class MemoryOrderRepository final : public OrderRepository {
    Id nextId_ = 1;
    mutable std::mutex mutex_;
    std::map<Id, WorkOrder> orders_;
public:
    // Allocate a monotonic ID; map nodes are traversed in ascending ID order.
    WorkOrder insert(WorkOrder order) override {
        std::lock_guard lock(mutex_);
        order.version = 0;
        if (nextId_ == std::numeric_limits<Id>::max())
            throw std::overflow_error("Order ID limit reached");
        order.id = nextId_;
        orders_.emplace(order.id, order);
        ++nextId_;
        return order;
    }

    // optional expresses absence without magic IDs or null dereferencing.
    std::optional<WorkOrder> find(Id id) const override {
        std::lock_guard lock(mutex_);
        const auto it = orders_.find(id);
        if (it == orders_.end()) return std::nullopt;
        return it->second;
    }

    // Return copies so that widgets never hold references into storage.
    std::vector<WorkOrder> all() const override {
        std::lock_guard lock(mutex_);
        std::vector<WorkOrder> result;
        result.reserve(orders_.size());
        for (const auto& [id, order] : orders_) result.push_back(order);
        return result;
    }

    // Never silently insert a missing record when an edit is requested.
    bool replace(const WorkOrder& order) override {
        std::lock_guard lock(mutex_);
        const auto it = orders_.find(order.id);
        if (it == orders_.end() || it->second.version != order.version) return false;
        if (order.version == std::numeric_limits<int>::max()) throw std::overflow_error("Version exhausted");
        it->second = order;
        ++it->second.version;
        return true;
    }

    // std::map::erase returns the number of removed records.
    bool erase(Id id, int version) override {
        std::lock_guard lock(mutex_);
        const auto it = orders_.find(id);
        if (it == orders_.end() || it->second.version != version) return false;
        orders_.erase(it);
        return true;
    }
};
} // namespace ops
