#include "OpsApplication.hpp"
#include "OrdersPage.hpp"
#include "Ui.hpp"
#include <Wt/WEnvironment.h>
#include <Wt/WPushButton.h>
#include <Wt/WStackedWidget.h>
#include <Wt/WTable.h>
#include <Wt/WTableCell.h>
#include <memory>

namespace ops {
// Construct the session's UI tree, register navigation and connect page events.
OpsApplication::OpsApplication(const Wt::WEnvironment& env) : Wt::WApplication(env) {
    setTitle("OpsFlow | Operations");
    useStyleSheet("css/app.css");
    seed();

    auto* shell = root()->addNew<Wt::WContainerWidget>();
    shell->addStyleClass("shell");
    auto* side = shell->addNew<Wt::WContainerWidget>();
    side->addStyleClass("sidebar");
    text(side, "OpsFlow", "brand");
    text(side, "OPERATIONS WORKSPACE", "eyebrow");
    dashboardNav_ = side->addNew<Wt::WPushButton>("Overview");
    ordersNav_ = side->addNew<Wt::WPushButton>("Work orders");
    text(side, "Session-local demo · Pass 1", "side-note");

    auto* main = shell->addNew<Wt::WContainerWidget>();
    main->addStyleClass("main");
    text(main, "Workspace / Operations", "breadcrumb");
    pages_ = main->addNew<Wt::WStackedWidget>();
    dashboard_ = pages_->addNew<Wt::WContainerWidget>();
    orders_ = pages_->addNew<OrdersPage>(service_);
    notFound_ = pages_->addNew<Wt::WContainerWidget>();
    text(notFound_, "Page not found", "page-title");
    auto* back = notFound_->addNew<Wt::WPushButton>("Return to overview");
    back->addStyleClass("button");
    back->clicked().connect([this] { setInternalPath("/dashboard", true); });

    // The internal path is navigation state, not authentication or permission.
    dashboardNav_->clicked().connect([this] { setInternalPath("/dashboard", true); });
    ordersNav_->clicked().connect([this] { setInternalPath("/orders", true); });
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

// Deterministic, fictional records are created separately for each new session.
void OpsApplication::seed() {
    auto a = service_.create("Inspect cooling system", "Northwind Engineering");
    service_.advance(a.id);
    service_.advance(a.id);
    auto b = service_.create("Replace circulation pump", "Harbour Facilities");
    service_.advance(b.id);
    service_.create("Safety audit", "Atlas Manufacturing");
    service_.create("Inventory reconciliation", "Harbour Facilities");
}

// Deep links and browser history use the same routing function as navigation.
void OpsApplication::navigate(const std::string& path) {
    const bool overview = path.empty() || path == "/" || path == "/dashboard";
    const bool workOrders = path == "/orders";
    dashboardNav_->setStyleClass(overview ? "nav selected" : "nav");
    ordersNav_->setStyleClass(workOrders ? "nav selected" : "nav");
    setInternalPathValid(overview || workOrders);
    if (overview) {
        refreshDashboard();
        pages_->setCurrentWidget(dashboard_);
    } else if (workOrders) {
        orders_->refresh();
        pages_->setCurrentWidget(orders_);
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
    for (const auto& order : service_.list()) {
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
