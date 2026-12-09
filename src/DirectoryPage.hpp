#pragma once
#include "Database.hpp"
#include <Wt/WContainerWidget.h>
#include <Wt/WSignal.h>

namespace Wt { class WLineEdit; class WText; }
namespace ops {
// One reusable directory editor for customers, employees and stock items.
class DirectoryPage final : public Wt::WContainerWidget {
    Database& database_;
    Directory kind_;
    DirectoryRow selected_;
    Wt::WLineEdit *name_, *detail_, *quantity_ = nullptr;
    Wt::WText *message_, *heading_;
    Wt::WContainerWidget* rows_;
    Wt::Signal<> changed_;
    void select(DirectoryRow row);
    void reset();
    void save();
public:
    DirectoryPage(Database& database, Directory kind);
    void refresh();
    Wt::Signal<>& changed() { return changed_; }
};
}
