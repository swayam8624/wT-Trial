#pragma once
#include "OrderService.hpp"
#include <Wt/WContainerWidget.h>
#include <Wt/WSignal.h>
#include <optional>

namespace Wt {
class WLineEdit;
class WComboBox;
class WPushButton;
class WText;
}
namespace ops {
// A composite page using composition: widgets handle presentation, a borrowed
// service handles rules. Child widgets are owned by this WContainerWidget.
class OrdersPage final : public Wt::WContainerWidget {
    OrderService& service_;
    Wt::Signal<> changed_;
    std::optional<int> selected_;
    Wt::WLineEdit *title_, *customer_, *search_;
    Wt::WComboBox *filter_, *sort_;
    Wt::WPushButton *save_, *advance_, *remove_, *reset_;
    Wt::WText *message_, *selection_;
    Wt::WContainerWidget* tableHost_;

    void select(int id);
    void resetForm();
    void save();
    void advance();
    void remove();
    void setMessage(const std::string& message, bool error = false);
public:
    explicit OrdersPage(OrderService& service);
    void refresh();
    Wt::Signal<>& changed() { return changed_; }
};
} // namespace ops
