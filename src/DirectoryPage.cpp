#include "DirectoryPage.hpp"
#include "Ui.hpp"
#include <Wt/WLabel.h>
#include <Wt/WLineEdit.h>
#include <Wt/WPushButton.h>
#include <Wt/WTable.h>
#include <Wt/WTableCell.h>
#include <charconv>

namespace ops {
namespace {
// Associate form labels with inputs for keyboard and accessibility support.
Wt::WLineEdit* input(Wt::WContainerWidget* parent, const char* caption) {
    auto* group = parent->addNew<Wt::WContainerWidget>();
    group->addStyleClass("field");
    auto* label = group->addNew<Wt::WLabel>(caption);
    auto* field = group->addNew<Wt::WLineEdit>();
    label->setBuddy(field);
    field->addStyleClass("control");
    return field;
}
}

DirectoryPage::DirectoryPage(Database& database, Directory kind, const Role& role)
    : database_(database), role_(role), kind_(kind) {
    text(this, kind == Directory::Customers ? "Customers" :
               kind == Directory::Employees ? "Employees" : "Inventory", "page-title");
    text(this, "Shared persistent records. Select a row to edit.", "muted");
    auto* panel = addNew<Wt::WContainerWidget>();
    panel->addStyleClass("panel");
    heading_ = text(panel, "New record", "section-title");
    auto* fields = panel->addNew<Wt::WContainerWidget>();
    fields->addStyleClass("fields");
    name_ = input(fields, "Name");
    detail_ = input(fields, kind == Directory::Customers ? "Email" :
                            kind == Directory::Employees ? "Department" : "SKU");
    if (kind == Directory::Inventory) quantity_ = input(fields, "Quantity");
    auto* actions = panel->addNew<Wt::WContainerWidget>();
    actions->addStyleClass("actions");
    auto* saveButton = actions->addNew<Wt::WPushButton>("Save record");
    saveButton->addStyleClass("button primary");
    saveButton->setDisabled(!allowed(role_, kind_ == Directory::Inventory ? Permission::Inventory : Permission::Directory));
    saveButton->clicked().connect(this, &DirectoryPage::save);
    auto* resetButton = actions->addNew<Wt::WPushButton>("New / cancel");
    resetButton->addStyleClass("button");
    resetButton->clicked().connect(this, &DirectoryPage::reset);
    message_ = text(panel, "", "message");
    rows_ = addNew<Wt::WContainerWidget>();
    rows_->addStyleClass("panel table-scroll");
    reset();
    refresh();
}

// Capture the displayed snapshot, including its version, not a model row
// number. The selected form remains stale until the user selects again.
void DirectoryPage::refresh() {
    requirePermission(role_, Permission::Read);
    rows_->clear();
    auto* table = rows_->addNew<Wt::WTable>();
    table->addStyleClass("orders-table");
    text(table->elementAt(0, 0), "ID");
    text(table->elementAt(0, 1), "Name");
    text(table->elementAt(0, 2), kind_ == Directory::Customers ? "Email" :
                                  kind_ == Directory::Employees ? "Department" : "SKU");
    if (quantity_) text(table->elementAt(0, 3), "Quantity");
    text(table->elementAt(0, quantity_ ? 4 : 3), "Action");
    table->setHeaderCount(1);
    int i = 1;
    for (const auto& row : database_.directory(kind_)) {
        text(table->elementAt(i, 0), std::to_string(row.id));
        text(table->elementAt(i, 1), row.name);
        text(table->elementAt(i, 2), row.detail);
        if (quantity_) text(table->elementAt(i, 3), std::to_string(row.quantity));
        auto* button = table->elementAt(i++, quantity_ ? 4 : 3)->addNew<Wt::WPushButton>("Select");
        button->addStyleClass("button");
        button->clicked().connect([this, row] { select(row); });
    }
}

void DirectoryPage::select(DirectoryRow row) {
    selected_ = std::move(row);
    updateText(heading_, "Editing #" + std::to_string(selected_.id));
    name_->setText(Wt::WString::fromUTF8(selected_.name));
    detail_->setText(Wt::WString::fromUTF8(selected_.detail));
    if (quantity_) quantity_->setText(std::to_string(selected_.quantity));
    updateText(message_, "");
}

void DirectoryPage::reset() {
    selected_ = {};
    updateText(heading_, "New record");
    name_->setText("");
    detail_->setText("");
    if (quantity_) quantity_->setText("0");
    updateText(message_, "");
}

// Parse quantities without silently accepting suffixes or overflowing int.
// Storage repeats validation and checks the version inside its transaction.
void DirectoryPage::save() {
    try {
        requirePermission(role_, kind_ == Directory::Inventory ? Permission::Inventory : Permission::Directory);
        auto row = selected_;
        row.name = name_->text().toUTF8();
        row.detail = detail_->text().toUTF8();
        if (quantity_) {
            const auto value = quantity_->text().toUTF8();
            const auto [end, ec] = std::from_chars(value.data(), value.data() + value.size(), row.quantity);
            if (ec != std::errc{} || end != value.data() + value.size() || row.quantity < 0)
                throw std::invalid_argument("Enter a non-negative whole quantity.");
        }
        database_.saveDirectory(kind_, std::move(row));
        reset();
        updateText(message_, "Record saved.");
        message_->setStyleClass("message");
        refresh();
        changed_.emit();
    } catch (const std::invalid_argument& e) {
        updateText(message_, e.what());
        message_->setStyleClass("message error");
    } catch (const std::exception&) {
        updateText(message_, "Database operation failed. Reload before retrying.");
        message_->setStyleClass("message error");
    }
}
}
