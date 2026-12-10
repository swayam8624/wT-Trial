#include "OpsApplication.hpp"
#include "OrdersPage.hpp"
#include "DirectoryPage.hpp"
#include "Ui.hpp"
#include <Wt/WEnvironment.h>
#include <Wt/WLineEdit.h>
#include <Wt/WLabel.h>
#include <Wt/WServer.h>
#include <Wt/WPushButton.h>
#include <Wt/WStackedWidget.h>
#include <Wt/WTable.h>
#include <Wt/WTableCell.h>
#include <memory>

namespace ops {
// Construct the session's UI tree, register navigation and connect page events.
OpsApplication::OpsApplication(const Wt::WEnvironment& env, Database& database,
    Credentials& credentials, Executor& executor, Wt::WServer& server)
    : Wt::WApplication(env), database_(database), credentials_(credentials),
      executor_(executor), server_(server), repository_(database) {
    setTitle("OpsFlow | Operations");
    useStyleSheet("css/app.css");
    showLogin();
}

// Only the sign-in form exists before successful authentication.
void OpsApplication::showLogin() {
    auto* panel = root()->addNew<Wt::WContainerWidget>();
    panel->addStyleClass("login-panel panel");
    text(panel,"OpsFlow","page-title");
    text(panel,"Sign in to the operations workspace","muted");
    auto* nameLabel=panel->addNew<Wt::WLabel>("Username");
    loginName_=panel->addNew<Wt::WLineEdit>();
    nameLabel->setBuddy(loginName_);
    loginName_->addStyleClass("control");
    auto* passLabel=panel->addNew<Wt::WLabel>("Password");
    loginPassword_=panel->addNew<Wt::WLineEdit>();
    passLabel->setBuddy(loginPassword_);
    loginPassword_->setEchoMode(Wt::EchoMode::Password);
    loginPassword_->addStyleClass("control");
    auto* button=panel->addNew<Wt::WPushButton>("Sign in");
    button->addStyleClass("button primary");
    button->clicked().connect(this,&OpsApplication::login);
    loginPassword_->enterPressed().connect(this,&OpsApplication::login);
    loginMessage_=text(panel,"","message error");
}

void OpsApplication::login() {
    if (role_!=Role::Anonymous) return;
    const auto identity=credentials_.authenticate(loginName_->text().toUTF8(),loginPassword_->text().toUTF8());
    loginPassword_->setText("");
    if (!identity) { updateText(loginMessage_,"Sign-in failed. Check credentials or try again later."); return; }
    role_=identity->role;
    username_=identity->name;
    changeSessionId(); // Rotate session identity after authentication.
    enableUpdates(true);
    // Defer removal of the emitting widget until a new session event.
    server_.post(sessionId(), [] {
        auto* app=dynamic_cast<OpsApplication*>(Wt::WApplication::instance());
        if (app && app->role_!=Role::Anonymous) {
            app->root()->clear();
            app->buildWorkspace();
            app->triggerUpdate();
        }
    });
}

void OpsApplication::logout() {
    // Revoke permissions before ending the session.
    role_=Role::Anonymous;
    username_.clear();
    quit();
}

void OpsApplication::buildWorkspace() {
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
    text(side, username_ + " · " + roleName(role_), "side-note");
    auto* signOut=side->addNew<Wt::WPushButton>("Sign out");
    signOut->addStyleClass("nav");
    signOut->clicked().connect(this,&OpsApplication::logout);

    auto* main = shell->addNew<Wt::WContainerWidget>();
    main->addStyleClass("main");
    text(main, "Workspace / Operations", "breadcrumb");
    pages_ = main->addNew<Wt::WStackedWidget>();
    dashboard_ = pages_->addNew<Wt::WContainerWidget>();
    orders_ = pages_->addNew<OrdersPage>(service_, database_);
    customers_ = pages_->addNew<DirectoryPage>(database_, Directory::Customers, role_);
    employees_ = pages_->addNew<DirectoryPage>(database_, Directory::Employees, role_);
    inventory_ = pages_->addNew<DirectoryPage>(database_, Directory::Inventory, role_);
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
    if (!allowed(role_, Permission::Read)) return;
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
    if (!allowed(role_, Permission::Read)) return;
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
    auto* reports=dashboard_->addNew<Wt::WContainerWidget>();
    reports->addStyleClass("panel");
    text(reports,"Background report","section-title");
    auto* generate=reports->addNew<Wt::WPushButton>("Generate workload summary");
    generate->addStyleClass("button primary");
    generate->clicked().connect(this,&OpsApplication::startReport);
    reportResult_=text(reports,reportRunning_?"Report running…":lastReport_,"muted");
}
// Worker holds process-owned dependencies and a session ID, not a widget.
// WServer::post restores the destination application context.
void OpsApplication::startReport() {
    if (!allowed(role_,Permission::Read) || reportRunning_) return;
    reportRunning_=true;
    updateText(reportResult_,"Generating report…");
    auto sid=sessionId();
    auto* db=&database_;
    auto* server=&server_;
    const bool accepted=executor_.submit([db,server,sid] {
        std::string result;
        try {
            DboOrderRepository repo(*db);
            const auto counts=repo.counts();
            result="Workload snapshot: "+std::to_string(counts.total)+" total, "+
                std::to_string(counts.pending)+" pending, "+
                std::to_string(counts.active)+" active, "+
                std::to_string(counts.completed)+" completed.";
        } catch (const std::exception&) { result="Report failed. Please retry."; }
        server->post(sid,[result=std::move(result)] {
            auto* app=dynamic_cast<OpsApplication*>(Wt::WApplication::instance());
            if (app && allowed(app->role_,Permission::Read)) app->finishReport(result);
        });
    });
    if (!accepted) { reportRunning_=false; updateText(reportResult_,"Queue busy. Please retry."); }
}
void OpsApplication::finishReport(const std::string& result) {
    reportRunning_=false;
    lastReport_=result;
    if (reportResult_) updateText(reportResult_,result);
    triggerUpdate();
}
} // namespace ops
