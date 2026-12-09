# OpsFlow — Wt Trial

C++20 / Wt 4 operational workflow learning application. Pass 2 adds persistent
SQLite storage using Wt::Dbo, relational customers and employees, inventory,
optimistic conflict detection, SQL-side search and a paged WTableView.

## Build and run (macOS)

```sh
brew install cmake wt
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="$(brew --prefix wt)"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/opsflow --docroot "$PWD/public" --http-address 127.0.0.1 --http-port 8080
```

Open http://127.0.0.1:8080. Use a Wt 4 installation containing the HTTP, Dbo
and DboSqlite3 components. If Wt reports missing resources, configure its
installed resources directory according to the distribution instructions.
Do not expose the repository or private database directory as docroot.

The default database is data/opsflow.db, outside public/. Set OPSFLOW_DB
to an alternative private database path. The server creates schema and seeds
fictional records only on first startup. Reopening retains changes. Do not
run multiple initialising server processes against a new file. No production
migration system or backup automation yet; unknown schema versions fail.

## Tests

```sh
# Core only: no Wt or database dependency.
cmake -S . -B build-core -DOPSFLOW_BUILD_WEB=OFF -DOPSFLOW_BUILD_DBO=OFF
cmake --build build-core --parallel
ctest --test-dir build-core --output-on-failure

# Dbo integration without the HTTP server.
cmake -S . -B build-db -DOPSFLOW_BUILD_WEB=OFF -DOPSFLOW_BUILD_DBO=ON -DCMAKE_PREFIX_PATH="$(brew --prefix wt)"
cmake --build build-db --parallel
ctest --test-dir build-db --output-on-failure
```

## Demo walkthrough

1. Overview starts with four orders. Create a customer and employee in their
   directory pages; add stock in Inventory with a unique SKU and quantity.
2. Work orders: choose an existing customer and optional employee; create an
   order. Search by title, customer or ID, filter status and change SQL sort.
3. Click an order row to edit it, start it or complete it. Completed orders
   cannot be edited; only pending orders can be deleted. New / cancel clears
   the form. Next/Previous retrieve bounded SQL pages of 25 rows.
4. Open a second private browser window. Both sessions share persisted records,
   but keep independent forms. Select the same order in both, save in one and
   then in the other. The latter must report a conflict; refresh and reselect.
5. Stop and restart the server; verify records survive and seeds do not repeat.

## Study order

| File | Concept |
|---|---|
| src/main.cpp | WRun, application factory, process-wide database lifetime |
| src/WorkOrder.hpp | Domain snapshot, stable 64-bit IDs, status enum, version |
| src/OrderRepository.hpp | Repository contract, CAS, virtual functions, RAII mutex |
| src/OrderService.cpp | Validation, state machine, query intent, stale-form version |
| src/Database.hpp | Dbo template mappings, belongsTo, hasMany, DTOs |
| src/Database.cpp | Session, pool, transactions, schema, flush, version checks, joins, bound SQL and aggregates |
| src/OrdersPage.cpp | Foreign-key selection, WStandardItemModel/WTableView, stable ID, pagination |
| src/DirectoryPage.cpp | Reusable editor, version checks, quantity parsing |
| src/OpsApplication.cpp | Session routing, dashboard, lifetime and signals |
| tests/OrderServiceTests.cpp | Portable core and CAS tests |
| tests/DatabaseTests.cpp | Real SQLite/Dbo integration, rollback, reopen, stale edits |

### Architecture and transaction decisions

Browser event -> WApplication -> OrderService -> OrderRepository ->
Dbo Session / Transaction -> pooled SQLite connection -> DTO -> model/view.

A service read followed by an unguarded write is unsafe with shared storage.
The domain snapshot carries the version it was read with. UI submissions carry
the original form version. The repository reloads and compares it inside the
write transaction; Dbo performs its own optimistic version check on flush.
A conflict never silently overwrites a newer row.

A single connection in the process-wide pool deliberately serialises database
operations for this embedded demo. Dbo sessions are short-lived per operation,
not globally shared. No live dbo::ptr escapes a repository operation. All
query values are bound; sort fragments are whitelisted. A joined DTO projection
avoids N+1 customer/employee queries. The read-only view uses a bounded
WStandardItemModel snapshot rather than exposing direct editable QueryModel
cells; mutations continue through business rules. Dashboard counts are SQL
aggregates. The directory views are intentionally small and unpaged.

### Limitations

Local demo only; no authentication or permissions yet, no background tasks,
cross-session push, production migrations, or audit log. Inventory is a basic
catalogue with versioned stock editing, not a work-order reservation ledger.
Directory records can be created and edited, not deleted, preserving history.
Email fields have required/length validation, not email-deliverability checks.
SQL search is ASCII-case-insensitive; limits count UTF-8 bytes. Offset pagination
can shift when concurrent rows are inserted; use keyset pagination for larger
production datasets. The current process pool is sized for simplicity rather
than measured throughput. Do not bind to a public interface before Pass 3.

### Development log

- Pass 1: session-local order management, navigation, services, tests.
- Pass 2: persistent Dbo repository, relational directories, optimistic locking,
  paged model-view, SQL aggregates and integration tests.
- Pass 3: authentication, permissions, notifications and background work.
- Pass 4: production configuration, deployment and interview walkthrough.

### References

[Wt Dbo tutorial](https://www.webtoolkit.eu/wt/doc/tutorial/dbo.html) |
[Session](https://www.webtoolkit.eu/wt/doc/reference/html/classWt_1_1Dbo_1_1Session.html) |
[WTableView](https://www.webtoolkit.eu/wt/doc/reference/html/classWt_1_1WTableView.html)

Application MIT license retained; Wt has its own licensing terms.
