# OpsFlow — Wt Trial

A compact C++20 / Wt 4 operational workflow application, developed as a four-pass learning project. Pass 1 introduces server-side widgets, session-local state, event handling, modern ownership, navigation, domain rules and dependency injection. The demo data is fictional.

## Run on macOS

Install CMake and a Wt 4 distribution with its built-in HTTP connector. Homebrew users can try:

```sh
brew install cmake wt
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="$(brew --prefix wt)"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/opsflow --docroot "$PWD/public" --http-address 127.0.0.1 --http-port 8080
```

Open http://127.0.0.1:8080 from the repository directory. If the installed Wt runtime reports missing resources, consult the Wt installation's resource configuration and expose its installed resources directory according to the distribution's instructions (not the entire source tree). If CMake cannot locate Wt, point CMAKE_PREFIX_PATH at the actual Wt installation.

## Core-only tests (no Wt installation)

```sh
cmake -S . -B build-core -DOPSFLOW_BUILD_WEB=OFF -DCMAKE_BUILD_TYPE=Debug
cmake --build build-core --parallel
ctest --test-dir build-core --output-on-failure
```

## Demo walkthrough

1. Overview begins with four seeded orders and live aggregates.
2. Open Work orders, create an order with a title and customer. Empty values are rejected.
3. Search by customer, title or ID, choose a status filter, and change sorting.
4. Select an order to edit or start it, then complete it. Only pending orders can be removed; completed orders cannot be edited.
5. Return to Overview and verify the totals. Navigate with browser history.
6. Open a separate private browser session: it should have an independent seeded dataset.

## Architecture and study order

Read in this order:

| File | Concepts |
|---|---|
| src/main.cpp | WRun, factory, executable and session lifecycle |
| src/OpsApplication.hpp / .cpp | WApplication, root ownership, member lifetime, navigation, WStackedWidget, custom signal |
| src/WorkOrder.hpp | Domain value, enum class, string ownership |
| src/OrderRepository.hpp | Virtual interfaces, polymorphism, map, optional, snapshots |
| src/OrderService.hpp / .cpp | Dependency injection, validation, state transitions, STL algorithms, exception handling |
| src/Ui.hpp | WString, plain text, widget ownership |
| src/OrdersPage.hpp / .cpp | WContainerWidget, WLabel, forms, WComboBox, WTable, lambda capture, observer pattern |
| public/css/app.css | Responsive layout, CSS grid, style classes |
| tests/OrderServiceTests.cpp | Service invariants, regression checks, template helper |
| CMakeLists.txt | Targets, C++ standard, linking, CTest |

Browser event -> Wt session -> OrdersPage slot -> OrderService -> OrderRepository -> value snapshot -> custom changed signal -> dashboard refresh -> browser update.

Repository is constructed before service. Application explicitly clears widgets before its member dependencies are destroyed. Raw widget pointers are observers; Wt owns the widget tree. Row callbacks capture an ID, not a reference to a temporary order. The table is rebuilt only by stable controls outside the table.

## Scope and limitations

This is Pass 1, not production software. Records are session-local and disappear when a new session starts; customers are text fields, not entities yet. No database, authentication, authorisation, background workers, paging or deployment are implemented. Search is ASCII case-insensitive and validation limits UTF-8 bytes. Destructive demo actions are restricted to pending records but do not yet have a confirmation dialog. The core-only test does not verify browser rendering or Wt integration.

## Development log

- Pass 1B: session-local work-order application, navigation, CRUD and status transitions, search/filter/sort, dashboard, comments and domain tests.
- Pass 2: Wt::Dbo and SQLite persistence, relational entities, transactions and model-based table.
- Pass 3: authentication, permissions, shared data and background work.
- Pass 4: production configuration, tests, deployment and interview walkthrough.

## References

- [Wt library overview](https://www.webtoolkit.eu/wt/wt4/doc/reference/html/overview.html)
- [Wt API reference](https://www.webtoolkit.eu/wt/doc/reference/html/)
- [Wt tutorial](https://www.webtoolkit.eu/wt/doc/tutorial/wt.html)

The application source is provided under the repository's MIT license. Wt itself has separate licensing terms; check them before commercial deployment.
