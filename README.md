# OpsFlow — Wt Trial (v1.0 learning milestone)

C++20 / Wt 4 operational workflow learning application. Pass 2 adds persistent
SQLite storage using Wt::Dbo, relational customers and employees, inventory,
optimistic conflict detection, SQL-side search and a paged WTableView.

## Build and run (macOS)

Wt is not a Homebrew formula. Install its dependencies through Homebrew and
build Wt itself from the upstream source. The version below matches the
Linux CI build; Boost 1.85 is selected to avoid newer Boost component changes.

```sh
brew install cmake ninja boost@1.85 openssl@3
export WT_PREFIX="$HOME/.local/wt-4.11.4"
mkdir -p "$HOME/.local/src"
git clone --depth 1 --branch 4.11.4 https://github.com/emweb/wt.git "$HOME/.local/src/wt-4.11.4"
cmake -S "$HOME/.local/src/wt-4.11.4" -B "$HOME/.local/src/wt-4.11.4/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$WT_PREFIX" \
    -DCONFIGDIR="$WT_PREFIX/etc/wt" \
    -DCMAKE_PREFIX_PATH="$(brew --prefix boost@1.85);$(brew --prefix openssl@3)" \
    -DBoost_ROOT="$(brew --prefix boost@1.85)" \
    -DOPENSSL_ROOT_DIR="$(brew --prefix openssl@3)" \
    -DBUILD_EXAMPLES=OFF -DBUILD_TESTS=OFF -DCONNECTOR_HTTP=ON \
    -DENABLE_HARU=OFF -DENABLE_PANGO=OFF -DENABLE_POSTGRES=OFF \
    -DENABLE_MYSQL=OFF -DENABLE_FIREBIRD=OFF -DENABLE_MSSQLSERVER=OFF
cmake --build "$HOME/.local/src/wt-4.11.4/build" --parallel 4
cmake --install "$HOME/.local/src/wt-4.11.4/build"
```

If the source directory already exists, skip cloning. Run the remaining commands
from the OpsFlow repository, using a fresh build directory:

```sh
cmake -S . -B build-mac -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$WT_PREFIX;$(brew --prefix boost@1.85);$(brew --prefix openssl@3)"
cmake --build build-mac --parallel 4
ctest --test-dir build-mac --output-on-failure
python3 scripts/provision.py admin admin
./build-mac/opsflow --docroot "$PWD/public" --resources-dir "$WT_PREFIX/share/Wt/resources" --http-address 127.0.0.1 --http-port 8080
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
cmake -S . -B build-db -DOPSFLOW_BUILD_WEB=OFF -DOPSFLOW_BUILD_DBO=ON -DCMAKE_PREFIX_PATH="$WT_PREFIX;$(brew --prefix boost@1.85);$(brew --prefix openssl@3)"
cmake --build build-db --parallel
ctest --test-dir build-db --output-on-failure
```

## Sign-in and permissions

Accounts are provisioned offline with salted PBKDF2-HMAC-SHA256 via OpenSSL; no default passwords. Restart to load account changes. Admin can edit all records; manager can edit orders and inventory; viewer can only read. Closed local demo, not full Wt::Auth registration, email verification or MFA. All authenticated roles see the shared dataset (not tenant-scoped).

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
| src/main.cpp | WServer, application factory, process-wide database lifetime |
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

Local demo only; no production migrations, audit log, MFA, distributed rate limiting or tenant-level isolation. Report completion uses WServer::post and server push; other sessions refresh manually. Inventory is a basic
catalogue with versioned stock editing, not a work-order reservation ledger.
Directory records can be created and edited, not deleted, preserving history.
Email fields have required/length validation, not email-deliverability checks.
SQL search is ASCII-case-insensitive; limits count UTF-8 bytes. Offset pagination
can shift when concurrent rows are inserted; use keyset pagination for larger
production datasets. The current process pool is sized for simplicity rather
than measured throughput. Do not expose directly to the internet. TLS and an appropriate reverse proxy are required.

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

## Pass 3B + 4B

Read src/Security.hpp/.cpp (role checks, KDF, throttling), src/Executor.hpp/.cpp (bounded worker queue, shutdown), src/OpsApplication.cpp (login, session rotation, server post, logout), tests/SecurityTests.cpp. OpenSSL is required even for core-only tests.

### Container deployment (local)

```sh
python3 scripts/provision.py admin admin
docker build -t opsflow .
# Linux: grant container UID 10001 access to private data; check Docker Desktop mount permissions on macOS.
docker run --rm -p 127.0.0.1:8080:8080 -v "$PWD/data:/app/data" opsflow
```

Never mount credentials into public/. Use TLS, backups, restricted connector access and appropriate reverse-proxy session routing for external deployment. Container builds run core and Dbo CTest suites. [Linux CI run 48507122298](https://github.com/swayam8624/wT-Trial/actions/runs/48507122298) built the application and passed all three tests. The macOS source installation and browser interaction are not yet verified.

### Interview demo

Sign in as admin; create a customer, employee and assigned order; show the SQL-backed model. Use two sessions to demonstrate stale-form rejection; generate the background workload summary; restart and check persistence. Sign in as viewer and demonstrate mutation rejection. Explain architecture and limits of verification.
