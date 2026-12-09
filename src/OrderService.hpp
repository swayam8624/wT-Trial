#pragma once
#include "OrderRepository.hpp"
#include <optional>
#include <string_view>

namespace ops {
class OrderService {
    // Borrowed dependency: the repository must outlive the service.
    OrderRepository& repo_;
    static std::string validate(std::string text, std::string_view field);
    WorkOrder require(Id id, std::optional<int> expected = {}) const;
public:
    explicit OrderService(OrderRepository& repo) : repo_(repo) {}
    WorkOrder create(std::string title, std::string customer, Id customerId = 0, Id employeeId = 0);
    void edit(Id id, std::string title, std::string customer, std::optional<int> expected = {},
              Id customerId = 0, Id employeeId = 0);
    void advance(Id id, std::optional<int> expected = {});
    void remove(Id id, std::optional<int> expected = {});
    std::optional<WorkOrder> find(Id id) const;
    std::vector<WorkOrder> list(std::string search = {},
                                std::optional<Status> filter = {},
                                Sort sort = Sort::Newest, int limit = 0, int offset = 0) const;
    Counts counts() const;
};
} // namespace ops
