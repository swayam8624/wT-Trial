#include "Database.hpp"
#include "OrderService.hpp"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>

using namespace ops;
namespace {
// Tests are always active, including Release builds.
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
template<class F> void rejects(F f) {
    try { f(); } catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("Expected business validation failure");
}
// Unique temporary directory with RAII cleanup; never touches the demo DB.
struct TempDirectory {
    std::filesystem::path path;
    TempDirectory() {
        auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        path = std::filesystem::temp_directory_path() / ("opsflow-test-" + std::to_string(stamp));
        if (!std::filesystem::create_directory(path)) throw std::runtime_error("Temp dir exists");
    }
    ~TempDirectory() { std::error_code ec; std::filesystem::remove_all(path, ec); }
};
}

int main() {
    try {
        TempDirectory temp;
        const auto path = (temp.path / "integration.db").string();
        Id created = 0;
        {
            Database db(path);
            DboOrderRepository a(db), b(db);
            OrderService alice(a), bob(b);
            check(alice.counts().total == 4, "seed once");
            auto customers = db.directory(Directory::Customers);
            auto employees = db.directory(Directory::Employees);
            check(customers.size() == 3 && employees.size() == 2, "directory seed");
            const auto c = customers.front();
            const auto e = employees.front();
            auto row = alice.create("Pump 100% check", c.name, c.id, e.id);
            created = row.id;
            check(bob.find(created)->employeeId == e.id, "cross-session relationship");
            check(alice.list("%").size() == 1, "literal substring search");
            check(alice.list({}, Status::Pending, Sort::Newest, 1, 0).front().id == created, "SQL pagination");
            check(alice.list({}, {}, Sort::Newest, 1, 1).size() == 1, "offset page");
            rejects([&] { alice.create("Bad customer", "Missing", 999999); });
            check(alice.counts().total == 5, "invalid relationship did not insert");
            auto stale = *bob.find(created);
            alice.edit(created, "Updated pump", c.name, stale.version, c.id, e.id);
            rejects([&] { bob.edit(created, "Stale overwrite", c.name, stale.version, c.id, e.id); });
            check(!b.replace(stale), "CAS conflict");
            check(!b.erase(created, stale.version), "stale deletion conflict");
            auto current = *alice.find(created);
            alice.advance(created, current.version);
            rejects([&] { bob.remove(created, current.version); });
            alice.advance(created);
            rejects([&] { alice.edit(created, "Forbidden", c.name); });
            rejects([&] { alice.remove(created); });

            // Flush is not commit: an explicit rollback must discard the row.
            {
                dbo::Session session;
                db.configure(session);
                dbo::Transaction tx(session);
                auto tempCustomer = session.addNew<CustomerEntity>();
                tempCustomer.modify()->name = "Rollback customer";
                session.flush();
                tx.rollback();
            }
            check(db.directory(Directory::Customers).size() == 3, "rollback after flush");

            db.saveDirectory(Directory::Inventory, {0, 0, "Gasket", "G-42", 7});
            auto stock = db.directory(Directory::Inventory);
            DirectoryRow gasket;
            for (const auto& item : stock) if (item.detail == "G-42") gasket = item;
            check(gasket.id != 0 && gasket.quantity == 7, "inventory persistence");
            auto changed = gasket;
            changed.quantity = 6;
            db.saveDirectory(Directory::Inventory, changed);
            rejects([&] { db.saveDirectory(Directory::Inventory, gasket); });
            rejects([&] { db.saveDirectory(Directory::Inventory, {0, 0, "Other", "G-42", 1}); });
            rejects([&] { db.saveDirectory(Directory::Inventory, {0, 0, "Bad", "NEG", -1}); });
            auto pending = alice.create("Delete this", c.name, c.id);
            alice.remove(pending.id);
            check(!bob.find(pending.id), "persistent deletion");
        }
        // Destroy and reopen the pool to verify data survives startup.
        {
            Database reopened(path);
            DboOrderRepository repo(reopened);
            OrderService service(repo);
            check(service.counts().total == 5, "no repeated seed");
            check(service.find(created)->title == "Updated pump", "reopen persistence");
            check(service.find(created)->status == Status::Completed, "reopen status");
        }
        std::cout << "Dbo integration checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
