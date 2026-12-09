#include "OpsApplication.hpp"
#include "OrdersPage.hpp"
#include "DirectoryPage.hpp"
#include "Ui.hpp"
#include <Wt/WEnvironment.h>
#include <Wt/WPushButton.h>
#include <Wt/WStackedWidget.h>
#include <Wt/WTable.h>
#include <Wt/WTableCell.h>
#include <memory>

namespace ops {
// Construct the session's UI tree, register navigation and connect page events.
OpsApplication::OpsApplication(const Wt::WEnvironment& env, Database& database)
    : Wt::WApplication(env), database_(database), repository_(database) {
    setTitle("OpsFlow | Operations");
    useStyleSheet("css/app.css");

    auto* shell = root()->addNew<Wt::WContainerWidget>();
    shell->addStyleClass("shell");
    auto* side = shell->addNew<Wt::WContainerWidget>();
    side->addStyleClass("sidebar");
    text(side, "OpsFlow", "brand");
    text(side, "OPERATIONS WORKSPACE", "eyebrow");
    dashboardNav_ = side->addNew<Wt::WPushButton>("Overview");
    ordersNav_ = side->addNew<Wt::WPushButton>("Work orders");
    customersNav_ = side->addNew<Wt::WPushButton>("Customers");
    employeesNav_ = side->addNew<Wt::WPushButton>("Employees");
    inventoryNav_ = side->addNew<Wt::WPushButton>("Inventory");
    text(side, "Persistent demo · Pass 2", "side-note");

    auto* main = shell->addNew<Wt::WContainerWidget>();
    main->addStyleClass("main");
    text(main, "Workspace / Operations", "breadcrumb");
    pages_ = main->addNew<Wt::WStackedWidget>();
    dashboard_ = pages_->addNew<Wt::WContainerWidget>();
    orders_ = pages_->addNew<OrdersPage>(service_, database_);
    customers_ = pages_->addNew<DirectoryPage>(database_, Directory::Customers);
    employees_ = pages_->addNew<DirectoryPage>(database_, Directory::Employees);
    inventory_ = pages_->addNew<DirectoryPage>(database_, Directory::Inventory);
    notFound_ = pages_->addNew<Wt::WContainerWidget>();
    text(notFound_, "Page not found", "page-title");
    auto* back = notFound_->addNew<Wt::WPushButton>("Return to overview");
    back->addStyleClass("button");
    back->clicked().connect([this] { setInternalPath("/dashboard", true); });

    // The internal path is navigation state, not authentication or permission.
    dashboardNav_->clicked().connect([this] { setInternalPath("/dashboard", true); });
    ordersNav_->clicked().connect([this] { setInternalPath("/orders", true); });
    customersNav_->clicked().connect([this] { setInternalPath("/customers", true); });
    employeesNav_->clicked().connect([this] { setInternalPath("/employees", true); });
    inventoryNav_->clicked().connect([this] { setInternalPath("/inventory", true); });
    internalPathChanged().connect(this, &OpsApplication::navigate);
    orders_->changed().connect(this, &OpsApplication::refreshDashboard);
    refreshDashboard();
    navigate(internalPath());
}

// Explicitly tear down borrowing child widgets before member services are
// destroyed. The base class subsequently destroys the now-empty root.
OpsApplication::~OpsApplication() {
    root()->clear();
}

// Deep links and browser history use the same routing function as navigation.
void OpsApplication::navigate(const std::string& path) {
    const bool overview = path.empty() || path == "/" || path == "/dashboard";
    const bool workOrders = path == "/orders";
    dashboardNav_->setStyleClass(overview ? "nav selected" : "nav");
    ordersNav_->setStyleClass(workOrders ? "nav selected" : "nav");
    customersNav_->setStyleClass(path == "/customers" ? "nav selected" : "nav");
    employeesNav_->setStyleClass(path == "/employees" ? "nav selected" : "nav");
    inventoryNav_->setStyleClass(path == "/inventory" ? "nav selected" : "nav");
    setInternalPathValid(overview || workOrders || path == "/customers" || path == "/employees" || path == "/inventory");
    if (overview) {
        refreshDashboard();
        pages_->setCurrentWidget(dashboard_);
    } else if (workOrders) {
        orders_->refresh();
        pages_->setCurrentWidget(orders_);
    } else if (path == "/customers") {
        customers_->refresh(); pages_->setCurrentWidget(customers_);
    } else if (path == "/employees") {
        employees_->refresh(); pages_->setCurrentWidget(employees_);
    } else if (path == "/inventory") {
        inventory_->refresh(); pages_->setCurrentWidget(inventory_);
    } else {
        pages_->setCurrentWidget(notFound_);
    }
}

// Recompute the dashboard from the service's authoritative state. Rebuilding
// this page cannot invalidate an event handler in the separate order editor.
void OpsApplication::refreshDashboard() {
    dashboard_->clear();
    text(dashboard_, "Operations overview", "page-title");
    text(dashboard_, "Track workload and recent activity.", "muted");
    auto* metrics = dashboard_->addNew<Wt::WContainerWidget>();
    metrics->addStyleClass("metrics");
    const auto counts = service_.counts();
    for (const auto& metric : {std::pair{"Total orders", counts.total},
                               std::pair{"Pending", counts.pending},
                               std::pair{"In progress", counts.active},
                               std::pair{"Completed", counts.completed}}) {
        auto* card = metrics->addNew<Wt::WContainerWidget>();
        card->addStyleClass("metric");
        text(card, metric.first, "muted");
        text(card, std::to_string(metric.second), "metric-number");
    }
    auto* summary = dashboard_->addNew<Wt::WContainerWidget>();
    summary->addStyleClass("panel");
    text(summary, "Recent work orders", "section-title");
    auto* table = summary->addNew<Wt::WTable>();
    table->addStyleClass("orders-table");
    int col = 0;
    for (auto name : {"ID", "Title", "Customer", "Status"})
        text(table->elementAt(0, col++), name);
    table->setHeaderCount(1);
    int row = 1;
    for (const auto& order : service_.list({}, {}, Sort::Newest, 5)) {
        if (row > 5) break;
        text(table->elementAt(row, 0), "#" + std::to_string(order.id));
        text(table->elementAt(row, 1), order.title);
        text(table->elementAt(row, 2), order.customer);
        text(table->elementAt(row, 3), label(order.status));
        ++row;
    }
    // The navigation button lives in the sidebar, so no emitting widget is
    // destroyed by refreshDashboard().
    text(summary, "Use Work orders in the sidebar to manage records.", "muted");
}
} // namespace ops
