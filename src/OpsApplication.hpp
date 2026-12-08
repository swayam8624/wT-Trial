#pragma once
#include "OrderService.hpp"
#include <Wt/WApplication.h>

namespace Wt {
class WContainerWidget;
class WStackedWidget;
class WPushButton;
}
namespace ops {
class OrdersPage;

// One instance per Wt session. Member declaration order is significant:
// the repository is constructed before its borrowing service.
class OpsApplication final : public Wt::WApplication {
    MemoryOrderRepository repository_;
    OrderService service_{repository_};
    Wt::WStackedWidget* pages_;
    Wt::WContainerWidget *dashboard_, *notFound_;
    OrdersPage* orders_;
    Wt::WPushButton *dashboardNav_, *ordersNav_;

    void seed();
    void navigate(const std::string& path);
    void refreshDashboard();
public:
    explicit OpsApplication(const Wt::WEnvironment& env);
    ~OpsApplication() override;
};
} // namespace ops
