#pragma once
#include "OrderService.hpp"
#include "Database.hpp"
#include "Security.hpp"
#include "Executor.hpp"
#include <Wt/WApplication.h>

namespace Wt {
class WContainerWidget;
class WStackedWidget;
class WPushButton;
class WText;
class WLineEdit;
class WServer;
}
namespace ops {
class OrdersPage;
class DirectoryPage;

// One instance per Wt session. Member declaration order is significant:
// the repository is constructed before its borrowing service.
class OpsApplication final : public Wt::WApplication {
    Database& database_;
    Credentials& credentials_;
    Executor& executor_;
    Wt::WServer& server_;
    Role role_ = Role::Anonymous;
    std::string username_;
    Wt::WLineEdit *loginName_ = nullptr, *loginPassword_ = nullptr;
    Wt::WText* loginMessage_ = nullptr;
    Wt::WText* reportResult_ = nullptr;
    bool reportRunning_ = false;
    std::string lastReport_ = "Ready";
    void showLogin();
    void login();
    void buildWorkspace();
    void startReport();
    void finishReport(const std::string& result);
    void logout();
    DboOrderRepository repository_;
    OrderService service_{repository_, role_};
    Wt::WStackedWidget* pages_;
    Wt::WContainerWidget *dashboard_, *notFound_;
    OrdersPage* orders_;
    Wt::WPushButton *dashboardNav_, *ordersNav_, *customersNav_, *employeesNav_, *inventoryNav_;
    DirectoryPage *customers_, *employees_, *inventory_;

    void navigate(const std::string& path);
    void refreshDashboard();
public:
    OpsApplication(const Wt::WEnvironment& env, Database& database, Credentials& credentials,
                   Executor& executor, Wt::WServer& server);
    ~OpsApplication() override;
};
} // namespace ops
