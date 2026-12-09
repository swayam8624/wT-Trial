#pragma once
#include "OrderService.hpp"
#include "Database.hpp"
#include <memory>
#include <Wt/WContainerWidget.h>
#include <Wt/WSignal.h>
#include <optional>

namespace Wt {
class WLineEdit;
class WComboBox;
class WPushButton;
class WText;
class WTableView;
class WStandardItemModel;
}
namespace ops {
// A composite page using composition: widgets handle presentation, a borrowed
// service handles rules. Child widgets are owned by this WContainerWidget.
class OrdersPage final : public Wt::WContainerWidget {
    OrderService& service_;
    Database& database_;
    std::vector<DirectoryRow> customers_, employees_;
    std::vector<WorkOrder> displayed_;
    std::shared_ptr<Wt::WStandardItemModel> model_;
    int offset_ = 0;
    int selectedVersion_ = 0;
    Wt::Signal<> changed_;
    std::optional<Id> selected_;
    Wt::WLineEdit *title_, *search_;
    Wt::WComboBox *customer_, *employee_;
    Wt::WComboBox *filter_, *sort_;
    Wt::WPushButton *save_, *advance_, *remove_, *reset_;
    Wt::WText *message_, *selection_, *pageInfo_;
    Wt::WPushButton *previous_, *next_;
    Wt::WTableView* view_;
    Wt::WContainerWidget* tableHost_;

    void select(const WorkOrder& order);
    void refreshChoices();
    void firstPage();
    Id selectedCustomer() const;
    Id selectedEmployee() const;
    void resetForm();
    void save();
    void advance();
    void remove();
    void setMessage(const std::string& message, bool error = false);
public:
    OrdersPage(OrderService& service, Database& database);
    void refresh();
    Wt::Signal<>& changed() { return changed_; }
};
} // namespace ops
