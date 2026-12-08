#pragma once
#include "WorkOrder.hpp"
#include <map>
#include <optional>
#include <vector>
#include <limits>
#include <stdexcept>
#include <utility>

namespace ops {
// Persistence contract. The virtual destructor permits destruction via the base
// pointer; returned values are snapshots, not aliases into repository storage.
class OrderRepository {
public:
    virtual ~OrderRepository() = default;
    virtual WorkOrder insert(WorkOrder order) = 0;
    virtual std::optional<WorkOrder> find(int id) const = 0;
    virtual std::vector<WorkOrder> all() const = 0;
    virtual bool replace(const WorkOrder& order) = 0;
    virtual bool erase(int id) = 0;
};

// Pass 1: one repository per WApplication session. No shared mutable global
// state, no persistence, and no claim of thread safety. Pass 2 replaces this.
class MemoryOrderRepository final : public OrderRepository {
    int nextId_ = 1;
    std::map<int, WorkOrder> orders_;
public:
    // Allocate a monotonic ID; map nodes are traversed in ascending ID order.
    WorkOrder insert(WorkOrder order) override {
        if (nextId_ == std::numeric_limits<int>::max())
            throw std::overflow_error("Order ID limit reached");
        order.id = nextId_;
        orders_.emplace(order.id, order);
        ++nextId_;
        return order;
    }

    // optional expresses absence without magic IDs or null dereferencing.
    std::optional<WorkOrder> find(int id) const override {
        const auto it = orders_.find(id);
        if (it == orders_.end()) return std::nullopt;
        return it->second;
    }

    // Return copies so that widgets never hold references into storage.
    std::vector<WorkOrder> all() const override {
        std::vector<WorkOrder> result;
        result.reserve(orders_.size());
        for (const auto& [id, order] : orders_) result.push_back(order);
        return result;
    }

    // Never silently insert a missing record when an edit is requested.
    bool replace(const WorkOrder& order) override {
        const auto it = orders_.find(order.id);
        if (it == orders_.end()) return false;
        it->second = order;
        return true;
    }

    // std::map::erase returns the number of removed records.
    bool erase(int id) override { return orders_.erase(id) != 0; }
};
} // namespace ops
