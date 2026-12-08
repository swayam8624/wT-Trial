#include "OrdersPage.hpp"
#include "Ui.hpp"
#include <Wt/WComboBox.h>
#include <Wt/WLabel.h>
#include <Wt/WLineEdit.h>
#include <Wt/WPushButton.h>
#include <Wt/WTable.h>
#include <Wt/WTableCell.h>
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
OrdersPage::OrdersPage(OrderService& service) : service_(service) {
    text(this, "Work orders", "page-title");
    text(this, "Create, assign and track operational work.", "muted");
    auto* editor = addNew<Wt::WContainerWidget>();
    editor->addStyleClass("panel");
    selection_ = text(editor, "New work order", "section-title");
    auto* fields = editor->addNew<Wt::WContainerWidget>();
    fields->addStyleClass("fields");
    title_ = field(fields, "Title");
    customer_ = field(fields, "Customer");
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

    // These member-function connections tie the receiver to its WObject.
    save_->clicked().connect(this, &OrdersPage::save);
    advance_->clicked().connect(this, &OrdersPage::advance);
    remove_->clicked().connect(this, &OrdersPage::remove);
    reset_->clicked().connect(this, &OrdersPage::resetForm);
    title_->enterPressed().connect(this, &OrdersPage::save);
    search_->textInput().connect(this, &OrdersPage::refresh);
    filter_->changed().connect(this, &OrdersPage::refresh);
    sort_->changed().connect(this, &OrdersPage::refresh);
    resetForm();
    refresh();
}

// Rebuild only the table. Row handlers capture IDs by value (not references to
// temporary snapshots). Selecting a row does not rebuild the emitting widget.
void OrdersPage::refresh() {
    std::optional<Status> filter;
    switch (filter_->currentIndex()) {
        case 1: filter = Status::Pending; break;
        case 2: filter = Status::Active; break;
        case 3: filter = Status::Completed; break;
        default: break;
    }
    const auto sort = sort_->currentIndex() == 1 ? Sort::Oldest :
                      sort_->currentIndex() == 2 ? Sort::Title : Sort::Newest;
    const auto rows = service_.list(search_->text().toUTF8(), filter, sort);
    tableHost_->clear();
    text(tableHost_, std::to_string(rows.size()) + " matching orders", "muted");
    auto* table = tableHost_->addNew<Wt::WTable>();
    table->addStyleClass("orders-table");
    int column = 0;
    for (auto heading : {"ID", "Title", "Customer", "Status", "Action"})
        text(table->elementAt(0, column++), heading);
    table->setHeaderCount(1);
    int row = 1;
    for (const auto& order : rows) {
        text(table->elementAt(row, 0), "#" + std::to_string(order.id));
        text(table->elementAt(row, 1), order.title);
        text(table->elementAt(row, 2), order.customer);
        text(table->elementAt(row, 3), label(order.status),
             order.status == Status::Completed ? "status done" :
             order.status == Status::Active ? "status active" : "status pending");
        auto* button = action(table->elementAt(row, 4), "Select");
        button->clicked().connect([this, id = order.id] { select(id); });
        ++row;
    }
    if (rows.empty()) text(tableHost_, "No work orders match the current filters.", "empty");
}

// Load a fresh value snapshot. Controls reflect business policy, but the
// service still enforces the same rules even if a client bypasses the UI.
void OrdersPage::select(int id) {
    const auto order = service_.find(id);
    if (!order) { resetForm(); setMessage("Order no longer exists.", true); return; }
    selected_ = id;
    updateText(selection_, "Editing order #" + std::to_string(id));
    title_->setText(Wt::WString::fromUTF8(order->title));
    customer_->setText(Wt::WString::fromUTF8(order->customer));
    const bool done = order->status == Status::Completed;
    title_->setDisabled(done);
    customer_->setDisabled(done);
    save_->setText("Save changes");
    save_->setDisabled(done);
    advance_->setText(order->status == Status::Pending ? "Start order" : "Complete order");
    advance_->setDisabled(done);
    remove_->setDisabled(order->status != Status::Pending);
    setMessage("Selected: " + std::string(label(order->status)));
}

// Reset the editor without touching repository state.
void OrdersPage::resetForm() {
    selected_.reset();
    updateText(selection_, "New work order");
    title_->setDisabled(false);
    customer_->setDisabled(false);
    title_->setText("");
    customer_->setText("");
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
        const auto customer = customer_->text().toUTF8();
        if (selected_) {
            service_.edit(*selected_, title, customer);
            setMessage("Order updated.");
        } else {
            const auto order = service_.create(title, customer);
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
        service_.advance(*selected_);
        select(*selected_);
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
        service_.remove(*selected_);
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
