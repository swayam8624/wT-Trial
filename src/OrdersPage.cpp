#include "OrdersPage.hpp"
#include "Ui.hpp"
#include <Wt/WComboBox.h>
#include <Wt/WLabel.h>
#include <Wt/WLineEdit.h>
#include <Wt/WPushButton.h>
#include <Wt/WTable.h>
#include <Wt/WTableCell.h>
#include <Wt/WTableView.h>
#include <Wt/WStandardItemModel.h>
#include <Wt/WStandardItem.h>
#include <Wt/WModelIndex.h>
#include <Wt/WLength.h>
#include <Wt/WEvent.h>
#include <algorithm>
#include <exception>

namespace ops {
namespace {
// A labelled field gives the browser a real label/input association.
Wt::WLineEdit* field(Wt::WContainerWidget* parent, const char* caption) {
    auto* group = parent->addNew<Wt::WContainerWidget>();
    group->addStyleClass("field");
    auto* labelWidget = group->addNew<Wt::WLabel>(caption);
    auto* input = group->addNew<Wt::WLineEdit>();
    labelWidget->setBuddy(input);
    input->addStyleClass("control");
    return input;
}

// Buttons are created by the owning container, never manually deleted.
Wt::WPushButton* action(Wt::WContainerWidget* parent, const char* caption,
                        const char* style = "button") {
    auto* result = parent->addNew<Wt::WPushButton>(caption);
    result->addStyleClass(style);
    return result;
}
}

// Build a stable editor and filters once. Only the table subtree is rebuilt;
// refreshing it never destroys the button currently executing a save callback.
OrdersPage::OrdersPage(OrderService& service, Database& database) : service_(service), database_(database) {
    text(this, "Work orders", "page-title");
    text(this, "Create, assign and track operational work.", "muted");
    auto* editor = addNew<Wt::WContainerWidget>();
    editor->addStyleClass("panel");
    selection_ = text(editor, "New work order", "section-title");
    auto* fields = editor->addNew<Wt::WContainerWidget>();
    fields->addStyleClass("fields");
    title_ = field(fields, "Title");
    // Foreign-key selection: display names, but retain stable IDs in snapshots.
    auto* customerGroup = fields->addNew<Wt::WContainerWidget>();
    customerGroup->addStyleClass("field");
    auto* customerLabel = customerGroup->addNew<Wt::WLabel>("Customer");
    customer_ = customerGroup->addNew<Wt::WComboBox>();
    customerLabel->setBuddy(customer_);
    customer_->addStyleClass("control");
    auto* employeeGroup = fields->addNew<Wt::WContainerWidget>();
    employeeGroup->addStyleClass("field");
    auto* employeeLabel = employeeGroup->addNew<Wt::WLabel>("Assigned employee");
    employee_ = employeeGroup->addNew<Wt::WComboBox>();
    employeeLabel->setBuddy(employee_);
    employee_->addStyleClass("control");
    refreshChoices();
    auto* actions = editor->addNew<Wt::WContainerWidget>();
    actions->addStyleClass("actions");
    save_ = action(actions, "Create order", "button primary");
    advance_ = action(actions, "Start");
    remove_ = action(actions, "Delete pending order", "button danger");
    reset_ = action(actions, "New / cancel");
    message_ = text(editor, "", "message");

    auto* controls = addNew<Wt::WContainerWidget>();
    controls->addStyleClass("panel fields filters");
    search_ = field(controls, "Search title, customer or ID");
    search_->setPlaceholderText("Search work orders");
    auto* filterGroup = controls->addNew<Wt::WContainerWidget>();
    filterGroup->addStyleClass("field");
    auto* filterLabel = filterGroup->addNew<Wt::WLabel>("Status");
    filter_ = filterGroup->addNew<Wt::WComboBox>();
    filterLabel->setBuddy(filter_);
    filter_->addStyleClass("control");
    for (auto value : {"All statuses", "Pending", "In progress", "Completed"})
        filter_->addItem(value);
    auto* sortGroup = controls->addNew<Wt::WContainerWidget>();
    sortGroup->addStyleClass("field");
    auto* sortLabel = sortGroup->addNew<Wt::WLabel>("Sort");
    sort_ = sortGroup->addNew<Wt::WComboBox>();
    sortLabel->setBuddy(sort_);
    sort_->addStyleClass("control");
    for (auto value : {"Newest first", "Oldest first", "Title"})
        sort_->addItem(value);
    tableHost_ = addNew<Wt::WContainerWidget>();
    tableHost_->addStyleClass("panel table-scroll");
    auto* pager = tableHost_->addNew<Wt::WContainerWidget>();
    pager->addStyleClass("actions");
    previous_ = action(pager, "Previous");
    next_ = action(pager, "Next");
    action(pager, "Refresh")->clicked().connect(this, &OrdersPage::refresh);
    pageInfo_ = text(pager, "", "muted");
    view_ = tableHost_->addNew<Wt::WTableView>();
    view_->resize(Wt::WLength("100%"), Wt::WLength(430));
    view_->setSortingEnabled(false); // SQL sorts the full result, not one page.
    view_->setEditTriggers({});
    view_->setSelectionMode(Wt::SelectionMode::Single);
    // The table displays only one bounded SQL page. Index positions are
    // translated immediately into the corresponding versioned DTO.
    view_->clicked().connect([this](const Wt::WModelIndex& index, const Wt::WMouseEvent&) {
        if (index.isValid() && index.row() >= 0 &&
            static_cast<std::size_t>(index.row()) < displayed_.size())
            select(displayed_[index.row()]);
    });
    previous_->clicked().connect([this] { offset_ = std::max(0, offset_ - 25); refresh(); });
    next_->clicked().connect([this] { if (offset_ <= 1000000) { offset_ += 25; refresh(); } });

    // These member-function connections tie the receiver to its WObject.
    save_->clicked().connect(this, &OrdersPage::save);
    advance_->clicked().connect(this, &OrdersPage::advance);
    remove_->clicked().connect(this, &OrdersPage::remove);
    reset_->clicked().connect(this, &OrdersPage::resetForm);
    title_->enterPressed().connect(this, &OrdersPage::save);
    search_->textInput().connect(this, &OrdersPage::firstPage);
    filter_->changed().connect(this, &OrdersPage::firstPage);
    sort_->changed().connect(this, &OrdersPage::firstPage);
    resetForm();
    refresh();
}

// Keep current selection by ID even when a directory changes or is reordered.
Id OrdersPage::selectedCustomer() const {
    const int i = customer_->currentIndex();
    return i > 0 && static_cast<std::size_t>(i) <= customers_.size() ? customers_[i-1].id : 0;
}
Id OrdersPage::selectedEmployee() const {
    const int i = employee_->currentIndex();
    return i > 0 && static_cast<std::size_t>(i) <= employees_.size() ? employees_[i-1].id : 0;
}
void OrdersPage::refreshChoices() {
    const Id c = selectedCustomer(), e = selectedEmployee();
    customers_ = database_.directory(Directory::Customers);
    employees_ = database_.directory(Directory::Employees);
    customer_->clear();
    employee_->clear();
    customer_->addItem("Choose customer");
    employee_->addItem("Unassigned");
    int ci = 0, ei = 0;
    for (const auto& row : customers_) {
        customer_->addItem(Wt::WString::fromUTF8(row.name));
        if (row.id == c) ci = customer_->count()-1;
    }
    for (const auto& row : employees_) {
        employee_->addItem(Wt::WString::fromUTF8(row.name + " (#" + std::to_string(row.id) + ")"));
        if (row.id == e) ei = employee_->count()-1;
    }
    customer_->setCurrentIndex(ci);
    employee_->setCurrentIndex(ei);
}

void OrdersPage::firstPage() { offset_ = 0; refresh(); }

// Fetch page size + one to determine whether a next page exists, without
// issuing a separate count query. View edits are disabled; business mutations
// still go through the service and repository.
void OrdersPage::refresh() {
    try {
        refreshChoices();
        std::optional<Status> filter;
        switch (filter_->currentIndex()) {
            case 1: filter = Status::Pending; break;
            case 2: filter = Status::Active; break;
            case 3: filter = Status::Completed; break;
            default: break;
        }
        const auto sort = sort_->currentIndex() == 1 ? Sort::Oldest :
                          sort_->currentIndex() == 2 ? Sort::Title : Sort::Newest;
        auto rows = service_.list(search_->text().toUTF8(), filter, sort, 26, offset_);
        if (rows.empty() && offset_ > 0) {
            offset_ = 0;
            rows = service_.list(search_->text().toUTF8(), filter, sort, 26, offset_);
        }
        const bool more = rows.size() > 25;
        if (more) rows.resize(25);
        displayed_ = std::move(rows);
        model_ = std::make_shared<Wt::WStandardItemModel>(static_cast<int>(displayed_.size()), 5);
        int col = 0;
        for (auto heading : {"ID", "Title", "Customer", "Status", "Assigned"})
            model_->setHeaderData(col++, Wt::Orientation::Horizontal, Wt::WString(heading));
        int rowIndex = 0;
        for (const auto& row : displayed_) {
            const std::string values[] = {std::to_string(row.id), row.title, row.customer,
                                          label(row.status), row.employee.empty() ? "Unassigned" : row.employee};
            for (int j = 0; j < 5; ++j) {
                auto item = std::make_unique<Wt::WStandardItem>(Wt::WString::fromUTF8(values[j]));
                item->setFlags(Wt::ItemFlag::Selectable);
                model_->setItem(rowIndex, j, std::move(item));
            }
            ++rowIndex;
        }
        view_->setModel(model_);
        view_->setSortingEnabled(false);
        previous_->setDisabled(offset_ == 0);
        next_->setDisabled(!more);
        updateText(pageInfo_, "Page " + std::to_string(offset_/25 + 1) +
                   " · " + std::to_string(displayed_.size()) + " orders · Click a row to edit");
    } catch (const std::exception&) {
        setMessage("Unable to refresh database records.", true);
    }
}

// Preserve the version associated with the values actually displayed.
// A later save must not silently replace another session's newer values.
void OrdersPage::select(const WorkOrder& order) {
    selected_ = order.id;
    selectedVersion_ = order.version;
    updateText(selection_, "Editing order #" + std::to_string(order.id));
    title_->setText(Wt::WString::fromUTF8(order.title));
    customer_->setCurrentIndex(0);
    employee_->setCurrentIndex(0);
    for (std::size_t i = 0; i < customers_.size(); ++i)
        if (customers_[i].id == order.customerId) customer_->setCurrentIndex(static_cast<int>(i)+1);
    for (std::size_t i = 0; i < employees_.size(); ++i)
        if (employees_[i].id == order.employeeId) employee_->setCurrentIndex(static_cast<int>(i)+1);
    const bool done = order.status == Status::Completed;
    title_->setDisabled(done);
    customer_->setDisabled(done);
    employee_->setDisabled(done);
    save_->setText("Save changes");
    save_->setDisabled(done);
    advance_->setText(order.status == Status::Pending ? "Start order" : "Complete order");
    advance_->setDisabled(done);
    remove_->setDisabled(order.status != Status::Pending);
    setMessage("Selected version " + std::to_string(order.version) + " · " + label(order.status));
}

// Reset the editor without touching repository state.
void OrdersPage::resetForm() {
    selected_.reset();
    updateText(selection_, "New work order");
    title_->setDisabled(false);
    customer_->setDisabled(false);
    employee_->setDisabled(false);
    title_->setText("");
    customer_->setCurrentIndex(0);
    employee_->setCurrentIndex(0);
    save_->setText("Create order");
    save_->setDisabled(false);
    advance_->setText("Start order");
    advance_->setDisabled(true);
    remove_->setDisabled(true);
    setMessage("");
}

// Handle expected business exceptions and emit a custom event after a successful
// change. The application listens to changed() to refresh dashboard aggregates.
void OrdersPage::save() {
    try {
        const auto title = title_->text().toUTF8();
        const Id customerId = selectedCustomer();
        if (!customerId) throw std::invalid_argument("Choose a customer.");
        const auto customer = customers_.at(static_cast<std::size_t>(customer_->currentIndex()-1)).name;
        if (selected_) {
            service_.edit(*selected_, title, customer, selectedVersion_, customerId, selectedEmployee());
            resetForm();
            setMessage("Order updated.");
        } else {
            const auto order = service_.create(title, customer, customerId, selectedEmployee());
            resetForm();
            setMessage("Created order #" + std::to_string(order.id) + ".");
        }
        refresh();
        changed_.emit();
    } catch (const std::invalid_argument& e) {
        setMessage(e.what(), true);
    } catch (const std::exception&) {
        setMessage("Unable to save order.", true);
    }
}

// Move the selected order through the explicit service state machine.
void OrdersPage::advance() {
    if (!selected_) return;
    try {
        service_.advance(*selected_, selectedVersion_);
        resetForm();
        setMessage("Order status updated.");
        refresh();
        changed_.emit();
    } catch (const std::invalid_argument& e) {
        setMessage(e.what(), true);
    } catch (const std::exception&) {
        setMessage("Unable to change status.", true);
    }
}

// A destructive operation is deliberately limited to pending demo orders.
void OrdersPage::remove() {
    if (!selected_) return;
    try {
        service_.remove(*selected_, selectedVersion_);
        resetForm();
        setMessage("Pending order deleted.");
        refresh();
        changed_.emit();
    } catch (const std::invalid_argument& e) {
        setMessage(e.what(), true);
    } catch (const std::exception&) {
        setMessage("Unable to delete order.", true);
    }
}

// Plain text is used even for validation messages; CSS controls appearance.
void OrdersPage::setMessage(const std::string& message, bool error) {
    updateText(message_, message);
    message_->setStyleClass(error ? "message error" : "message");
}
} // namespace ops
