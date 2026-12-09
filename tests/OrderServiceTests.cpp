#include "OrderService.hpp"
#include <iostream>
#include <stdexcept>
#include <string>

using namespace ops;

// Unlike assert(), this check remains active in Release builds.
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

// Verify expected errors without accepting unrelated exception types.
template<class Function>
void rejects(Function operation) {
    try { operation(); }
    catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("Expected invalid_argument");
}

int main() {
    try {
        MemoryOrderRepository repo;
        OrderService service(repo);
        check(service.counts().total == 0, "empty repository");
        rejects([&] { service.create("   ", "Customer"); });
        rejects([&] { service.create("Order", " "); });
        rejects([&] { service.create(std::string(161, 'a'), "Customer"); });
        check(service.counts().total == 0, "invalid create must not insert");
        auto a = service.create("  Inspect pump ", " Northwind ");
        auto b = service.create("Audit", "Atlas");
        check(a.id == 1 && b.id == 2, "monotonic IDs");
        check(a.title == "Inspect pump" && a.customer == "Northwind", "trim input");
        check(service.list("PUMP").size() == 1, "case insensitive search");
        check(service.list("atlas").size() == 1, "customer search");
        check(service.list("2").front().id == b.id, "ID search");
        check(service.list({}, Status::Pending).size() == 2, "status filter");
        check(service.list().front().id == b.id, "newest sort");
        check(service.list({}, {}, Sort::Oldest).front().id == a.id, "oldest sort");
        check(service.list({}, {}, Sort::Title).front().id == b.id, "title sort");
        service.edit(a.id, "Repair pump", "Northwind");
        rejects([&] { service.edit(a.id, "Changed", " "); });
        check(service.find(a.id)->title == "Repair pump", "invalid edit atomicity");
        service.advance(a.id);
        check(service.counts().active == 1, "start order");
        rejects([&] { service.remove(a.id); });
        service.advance(a.id);
        check(service.counts().completed == 1, "complete order");
        rejects([&] { service.advance(a.id); });
        rejects([&] { service.edit(a.id, "Changed", "Northwind"); });
        rejects([&] { service.remove(a.id); });
        service.remove(b.id);
        check(!service.find(b.id), "delete pending");
        rejects([&] { service.remove(b.id); });
        rejects([&] { service.advance(999); });
        rejects([&] { service.edit(999, "X", "Y"); });
        check(service.create("Another", "Atlas").id == 3, "do not reuse IDs");
        const auto counts = service.counts();
        check(counts.total == 2 && counts.pending == 1 && counts.completed == 1 &&
              counts.active == 0, "final counts");
        MemoryOrderRepository isolated;
        OrderService anotherSession(isolated);
        check(anotherSession.counts().total == 0, "session isolation");
        auto copy = service.find(a.id);
        copy->title = "Mutated snapshot";
        check(service.find(a.id)->title == "Repair pump", "snapshot isolation");
        auto newest = service.list({}, {}, Sort::Newest, 1, 0);
        check(newest.size() == 1 && newest[0].id == 3, "bounded page");
        check(service.list({}, {}, Sort::Newest, 1, 1).front().id == a.id, "page offset");
        const auto before = *service.find(3);
        service.edit(3, "Updated", "Atlas", before.version);
        rejects([&] { service.edit(3, "Stale", "Atlas", before.version); });
        check(service.find(3)->title == "Updated", "stale form did not overwrite");
        check(!repo.replace(before), "repository CAS prevents lost update");
        check(!repo.erase(3, before.version), "repository CAS prevents stale deletion");
        std::cout << "All order service checks passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
