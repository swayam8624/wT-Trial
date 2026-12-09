#pragma once
#include "OrderService.hpp"
#include "Database.hpp"
#include <Wt/WApplication.h>

namespace Wt {
class WContainerWidget;
class WStackedWidget;
class WPushButton;
}
namespace ops {
class OrdersPage;
class DirectoryPage;

// One instance per Wt session. Member declaration order is significant:
// the repository is constructed before its borrowing service.
class OpsApplication final : public Wt::WApplication {
    Database& database_;
    DboOrderRepository repository_;
    OrderService service_{repository_};
    Wt::WStackedWidget* pages_;
    Wt::WContainerWidget *dashboard_, *notFound_;
    OrdersPage* orders_;
    Wt::WPushButton *dashboardNav_, *ordersNav_, *customersNav_, *employeesNav_, *inventoryNav_;
    DirectoryPage *customers_, *employees_, *inventory_;

    void navigate(const std::string& path);
    void refreshDashboard();
public:
    OpsApplication(const Wt::WEnvironment& env, Database& database);
    ~OpsApplication() override;
};
} // namespace ops
