#include "Database.hpp"
#include <Wt/Dbo/backend/Sqlite3.h>
#include <Wt/Dbo/Exception.h>
#include <Wt/Dbo/SqlConnection.h>
#include <filesystem>
#include <tuple>
#include <utility>

namespace ops {
namespace {
// User input is validated before opening the write transaction.
std::string required(std::string value, const char* field) {
    auto begin = value.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) throw std::invalid_argument(std::string(field) + " is required.");
    value = value.substr(begin, value.find_last_not_of(" \t\r\n") - begin + 1);
    if (value.size() > 160) throw std::invalid_argument("Value exceeds 160 UTF-8 bytes.");
    return value;
}

// Reject corrupted/unknown persisted enum values instead of displaying them.
Status checkedStatus(int value) {
    if (value < 0 || value > 2) throw std::runtime_error("Invalid stored order status");
    return static_cast<Status>(value);
}

// A single joined projection avoids lazy-loading one customer per order.
// COALESCE represents the optional employee as ID zero in ordinary C++.
using OrderRow = std::tuple<Id, std::string, std::string, int, int, Id, Id, std::string>;
constexpr auto orderSql =
    "select w.id, w.title, c.name, w.status, w.version, c.id, "
    "coalesce(e.id, 0), coalesce(e.name, '') from work_order w "
    "join customer c on c.id = w.customer_id "
    "left join employee e on e.id = w.employee_id";

WorkOrder snapshot(const OrderRow& row) {
    const auto& [id, title, customer, status, version, customerId, employeeId, employee] = row;
    return {id, title, customer, checkedStatus(status), version, customerId, employeeId, employee};
}

// find() rather than load() lets us handle absent rows explicitly.
template<class Entity>
dbo::ptr<Entity> byId(dbo::Session& session, Id id) {
    return session.find<Entity>().where("id = ?").bind(id).resultValue();
}

// IDs are authoritative. The name fallback supports existing service callers;
// the UI always sends the selected relational ID.
dbo::ptr<CustomerEntity> customerFor(dbo::Session& session, const WorkOrder& order) {
    auto customer = order.customerId ? byId<CustomerEntity>(session, order.customerId)
        : session.find<CustomerEntity>().where("name = ?").bind(order.customer).resultValue();
    if (!customer) throw std::invalid_argument("Choose an existing customer.");
    return customer;
}

dbo::ptr<EmployeeEntity> employeeFor(dbo::Session& session, Id id) {
    if (!id) return {};
    auto employee = byId<EmployeeEntity>(session, id);
    if (!employee) throw std::invalid_argument("Employee no longer exists.");
    return employee;
}
}

// One SQLite connection intentionally serialises demo DB operations within
// this process; the pool is still borrowed only during a transaction.
Database::Database(const std::string& path) {
    const auto parent = std::filesystem::path(path).parent_path();
    if (!parent.empty()) std::filesystem::create_directories(parent);
    auto connection = std::make_unique<dbo::backend::Sqlite3>(path);
    connection->executeSql("PRAGMA foreign_keys = ON");
    connection->executeSql("PRAGMA busy_timeout = 5000");
    // WAL allows other-process readers to coexist with a writer.
    connection->executeSql("PRAGMA journal_mode = WAL");
    pool_ = std::make_unique<dbo::FixedSqlConnectionPool>(std::move(connection), 1);
    initialise();
}

// Every short-lived session registers exactly the same table mapping.
void Database::configure(dbo::Session& session) const {
    session.setConnectionPool(*pool_);
    session.mapClass<CustomerEntity>("customer");
    session.mapClass<EmployeeEntity>("employee");
    session.mapClass<InventoryEntity>("inventory");
    session.mapClass<OrderEntity>("work_order");
}

// Initialise before accepting browser sessions. An outer transaction covers
// schema, indexes and sample rows. Unexpected partial/old schema fails loudly.
void Database::initialise() {
    dbo::Session session;
    configure(session);
    dbo::Transaction tx(session);
    const auto existing = session.query<int>(
        "select count(*) from sqlite_master where type = 'table' "
        "and name in ('customer','employee','inventory','work_order','ops_schema')").resultValue();
    if (existing == 5) {
        if (session.query<int>("select version from ops_schema").resultValue() != 1)
            throw std::runtime_error("Unsupported OpsFlow schema version");
        tx.commit();
        return;
    }
    if (existing != 0) throw std::runtime_error("Incomplete OpsFlow schema; refusing to overwrite");
    session.createTables();
    session.execute("create table ops_schema (version integer not null)");
    session.execute("insert into ops_schema (version) values (1)");
    session.execute("create unique index customer_name_uq on customer(name)");
    session.execute("create unique index inventory_sku_uq on inventory(sku)");
    session.execute("create index order_status_id on work_order(status, id)");
    session.execute("create index order_customer_id on work_order(customer_id)");
    session.execute("create index order_employee_id on work_order(employee_id)");

    auto a = session.addNew<CustomerEntity>();
    a.modify()->name = "Northwind Engineering";
    a.modify()->email = "northwind@example.test";
    auto b = session.addNew<CustomerEntity>();
    b.modify()->name = "Harbour Facilities";
    b.modify()->email = "harbour@example.test";
    auto c = session.addNew<CustomerEntity>();
    c.modify()->name = "Atlas Manufacturing";
    c.modify()->email = "atlas@example.test";

    auto engineer = session.addNew<EmployeeEntity>();
    engineer.modify()->name = "Alex Morgan";
    engineer.modify()->department = "Engineering";
    auto inspector = session.addNew<EmployeeEntity>();
    inspector.modify()->name = "Sam Patel";
    inspector.modify()->department = "Quality";

    // Seed only on initial schema creation, never on a new web session.
    auto seedOrder = [&](const char* title, dbo::ptr<CustomerEntity> customer,
                         int status, dbo::ptr<EmployeeEntity> employee = {}) {
        auto order = session.addNew<OrderEntity>();
        auto edit = order.modify();
        edit->title = title;
        edit->customer = customer;
        edit->employee = employee;
        edit->status = status;
    };
    seedOrder("Inspect cooling system", a, 2, inspector);
    seedOrder("Replace circulation pump", b, 1, engineer);
    seedOrder("Safety audit", c, 0);
    seedOrder("Inventory reconciliation", b, 0);
    auto stock = session.addNew<InventoryEntity>();
    stock.modify()->name = "Circulation pump";
    stock.modify()->sku = "PUMP-001";
    stock.modify()->quantity = 12;
    tx.commit();
}

// Read a small directory into value snapshots. Directory pages intentionally
// do not expose arbitrary live ORM pointers to widget callbacks.
std::vector<DirectoryRow> Database::directory(Directory kind) const {
    dbo::Session session;
    configure(session);
    dbo::Transaction tx(session);
    std::vector<DirectoryRow> rows;
    using Row = std::tuple<Id, int, std::string, std::string, int>;
    const char* sql = kind == Directory::Customers
        ? "select id, version, name, email, 0 from customer"
        : kind == Directory::Employees
        ? "select id, version, name, department, 0 from employee"
        : "select id, version, name, sku, quantity from inventory";
    for (const auto& [id, version, name, detail, qty] :
         session.query<Row>(sql).orderBy("name asc, id asc").resultList())
        rows.push_back({id, version, name, detail, qty});
    tx.commit();
    return rows;
}

// Directories use the same optimistic version policy as orders. We do not
// allow deletion of directory records in this milestone to preserve history.
void Database::saveDirectory(Directory kind, DirectoryRow row) {
    row.name = required(std::move(row.name), "Name");
    row.detail = required(std::move(row.detail), "Detail");
    if (row.quantity < 0) throw std::invalid_argument("Quantity cannot be negative.");
    dbo::Session session;
    configure(session);
    try {
        dbo::Transaction tx(session);
        auto get = [&]<class Entity>() -> dbo::ptr<Entity> {
            if (!row.id) return session.addNew<Entity>();
            auto entity = byId<Entity>(session, row.id);
            if (!entity || entity.version() != row.version) throw ConflictError();
            return entity;
        };
        if (kind == Directory::Customers) {
            if (session.query<long long>("select count(*) from customer where name = ? and id <> ?")
                    .bind(row.name).bind(row.id).resultValue() != 0)
                throw std::invalid_argument("Customer name already exists.");
            auto entity = get.template operator()<CustomerEntity>();
            auto edit = entity.modify();
            edit->name = row.name;
            edit->email = row.detail;
        } else if (kind == Directory::Employees) {
            auto entity = get.template operator()<EmployeeEntity>();
            auto edit = entity.modify();
            edit->name = row.name;
            edit->department = row.detail;
        } else {
            if (session.query<long long>("select count(*) from inventory where sku = ? and id <> ?")
                    .bind(row.detail).bind(row.id).resultValue() != 0)
                throw std::invalid_argument("SKU already exists.");
            auto entity = get.template operator()<InventoryEntity>();
            auto edit = entity.modify();
            edit->name = row.name;
            edit->sku = row.detail;
            edit->quantity = row.quantity;
        }
        tx.commit();
    } catch (const dbo::StaleObjectException&) {
        throw ConflictError();
    }
}

// Create an entity with valid relationships, flush for generated identity,
// then return a value snapshot only after committing the transaction.
WorkOrder DboOrderRepository::insert(WorkOrder order) {
    dbo::Session session;
    database_.configure(session);
    dbo::Transaction tx(session);
    auto customer = customerFor(session, order);
    auto employee = employeeFor(session, order.employeeId);
    auto entity = session.addNew<OrderEntity>();
    {
        auto edit = entity.modify();
        edit->title = order.title;
        edit->status = static_cast<int>(order.status);
        edit->customer = customer;
        edit->employee = employee;
    }
    session.flush();
    order.id = entity.id();
    order.version = entity.version();
    order.customerId = customer.id();
    order.customer = customer->name;
    order.employee = employee ? employee->name : "";
    tx.commit();
    return order;
}

// The result is detached from the session before returning to the UI.
std::optional<WorkOrder> DboOrderRepository::find(Id id) const {
    dbo::Session session;
    database_.configure(session);
    dbo::Transaction tx(session);
    std::optional<WorkOrder> result;
    for (const auto& row : session.query<OrderRow>(orderSql).where("w.id = ?").bind(id).resultList())
        result = snapshot(row);
    tx.commit();
    return result;
}

// The service's policy was evaluated against order.version. Compare that
// exact version again inside this transaction, then let Dbo check it at flush.
bool DboOrderRepository::replace(const WorkOrder& order) {
    dbo::Session session;
    database_.configure(session);
    try {
        dbo::Transaction tx(session);
        auto entity = byId<OrderEntity>(session, order.id);
        if (!entity || entity.version() != order.version) { tx.rollback(); return false; }
        auto customer = customerFor(session, order);
        auto employee = employeeFor(session, order.employeeId);
        {
            auto edit = entity.modify();
            edit->title = order.title;
            edit->status = static_cast<int>(order.status);
            edit->customer = customer;
            edit->employee = employee;
        }
        tx.commit();
        return true;
    } catch (const dbo::StaleObjectException&) { return false; }
}

// Version check applies to deletion too, preventing deletion after another
// user has started the same pending order.
bool DboOrderRepository::erase(Id id, int version) {
    dbo::Session session;
    database_.configure(session);
    try {
        dbo::Transaction tx(session);
        auto entity = byId<OrderEntity>(session, id);
        if (!entity || entity.version() != version) { tx.rollback(); return false; }
        entity.remove();
        tx.commit();
        return true;
    } catch (const dbo::StaleObjectException&) { return false; }
}

std::vector<WorkOrder> DboOrderRepository::all() const {
    return list({}, {}, Sort::Oldest, 0, 0);
}

// SQL-side literal substring search, filtering, deterministic ordering, and
// pagination. Bind values; order expressions come only from a fixed enum.
std::vector<WorkOrder> DboOrderRepository::list(std::string search,
    std::optional<Status> filter, Sort sort, int limit, int offset) const {
    if (limit < 0 || offset < 0) throw std::invalid_argument("Invalid page");
    dbo::Session session;
    database_.configure(session);
    dbo::Transaction tx(session);
    auto query = session.query<OrderRow>(orderSql);
    if (filter) query.where("w.status = ?").bind(static_cast<int>(*filter));
    if (!search.empty())
        query.where("(instr(lower(w.title),lower(?)) > 0 or "
                    "instr(lower(c.name),lower(?)) > 0 or instr(cast(w.id as text),?) > 0)")
             .bind(search).bind(search).bind(search);
    query.orderBy(sort == Sort::Title ? "w.title asc, w.id asc" :
                  sort == Sort::Newest ? "w.id desc" : "w.id asc");
    if (limit > 0) query.limit(limit);
    if (offset > 0) query.offset(offset);
    std::vector<WorkOrder> result;
    for (const auto& row : query.resultList()) result.push_back(snapshot(row));
    tx.commit();
    return result;
}

// Aggregate in SQL rather than materialising every order into application RAM.
Counts DboOrderRepository::counts() const {
    dbo::Session session;
    database_.configure(session);
    dbo::Transaction tx(session);
    Counts counts;
    using Row = std::tuple<int, long long>;
    for (const auto& [value, count] : session.query<Row>(
            "select status, count(*) from work_order group by status").resultList()) {
        counts.total += count;
        switch (checkedStatus(value)) {
            case Status::Pending: counts.pending = count; break;
            case Status::Active: counts.active = count; break;
            case Status::Completed: counts.completed = count; break;
        }
    }
    tx.commit();
    return counts;
}
} // namespace ops
