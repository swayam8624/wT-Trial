#pragma once
#include "OrderRepository.hpp"
#include <optional>
#include <string_view>

namespace ops {
// Sorting is a UI preference, not an instruction to change persistent state.
enum class Sort { Newest, Oldest, Title };

class OrderService {
    // Borrowed dependency: the repository must outlive the service.
    OrderRepository& repo_;
    static std::string validate(std::string text, std::string_view field);
    WorkOrder require(int id) const;
public:
    explicit OrderService(OrderRepository& repo) : repo_(repo) {}
    WorkOrder create(std::string title, std::string customer);
    void edit(int id, std::string title, std::string customer);
    void advance(int id);
    void remove(int id);
    std::optional<WorkOrder> find(int id) const;
    std::vector<WorkOrder> list(std::string search = {},
                                std::optional<Status> filter = {},
                                Sort sort = Sort::Newest) const;
    Counts counts() const;
};
} // namespace ops
