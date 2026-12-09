#pragma once
#include "OrderRepository.hpp"
#include <Wt/Dbo/Dbo.h>
#include <Wt/Dbo/FixedSqlConnectionPool.h>
#include <memory>

namespace ops {
namespace dbo = Wt::Dbo;

// These classes are persistence mappings, not UI DTOs. Dbo supplies id and
// version fields automatically. The order side stores foreign keys.
class OrderEntity;
class CustomerEntity {
public:
    std::string name, email;
    dbo::collection<dbo::ptr<OrderEntity>> orders;
    template<class A> void persist(A& a) {
        dbo::field(a, name, "name");
        dbo::field(a, email, "email");
        dbo::hasMany(a, orders, dbo::ManyToOne, "customer");
    }
};
class EmployeeEntity {
public:
    std::string name, department;
    dbo::collection<dbo::ptr<OrderEntity>> orders;
    template<class A> void persist(A& a) {
        dbo::field(a, name, "name");
        dbo::field(a, department, "department");
        dbo::hasMany(a, orders, dbo::ManyToOne, "employee");
    }
};
class InventoryEntity {
public:
    std::string name, sku;
    int quantity = 0;
    template<class A> void persist(A& a) {
        dbo::field(a, name, "name");
        dbo::field(a, sku, "sku");
        dbo::field(a, quantity, "quantity");
    }
};
class OrderEntity {
public:
    std::string title;
    int status = 0;
    dbo::ptr<CustomerEntity> customer;
    dbo::ptr<EmployeeEntity> employee;
    template<class A> void persist(A& a) {
        dbo::field(a, title, "title");
        dbo::field(a, status, "status");
        dbo::belongsTo(a, customer, "customer", dbo::NotNull);
        dbo::belongsTo(a, employee, "employee"); // Nullable association.
    }
};

enum class Directory { Customers, Employees, Inventory };
struct DirectoryRow {
    Id id = 0;
    int version = 0;
    std::string name, detail;
    int quantity = 0;
};

// One process-owned pool, no shared mutable Dbo session. Each operation opens
// a short-lived session to avoid stale identity maps and returns value DTOs.
class Database {
    std::unique_ptr<dbo::FixedSqlConnectionPool> pool_;
    void initialise();
public:
    explicit Database(const std::string& path);
    void configure(dbo::Session& session) const;
    std::vector<DirectoryRow> directory(Directory kind) const;
    void saveDirectory(Directory kind, DirectoryRow row);
};

// Database-backed implementation of the same contract used by the memory
// tests. Version validation and the ORM's versioned write are one transaction.
class DboOrderRepository final : public OrderRepository {
    Database& database_;
public:
    explicit DboOrderRepository(Database& database) : database_(database) {}
    WorkOrder insert(WorkOrder order) override;
    std::optional<WorkOrder> find(Id id) const override;
    std::vector<WorkOrder> all() const override;
    bool replace(const WorkOrder& order) override;
    bool erase(Id id, int version) override;
    std::vector<WorkOrder> list(std::string search, std::optional<Status> filter,
                               Sort sort, int limit, int offset) const override;
    Counts counts() const override;
};
} // namespace ops
