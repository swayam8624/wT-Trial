#pragma once
#include <Wt/WContainerWidget.h>
#include <Wt/WString.h>
#include <Wt/WText.h>
#include <string>

namespace ops {
// All dynamic text uses Plain mode, so a customer name containing HTML is
// displayed as text. The container owns the widget returned by addNew.
inline Wt::WText* text(Wt::WContainerWidget* parent, const std::string& value,
                       const char* style = "") {
    auto* widget = parent->addNew<Wt::WText>();
    widget->setTextFormat(Wt::TextFormat::Plain);
    widget->setText(Wt::WString::fromUTF8(value));
    if (*style) widget->addStyleClass(style);
    return widget;
}

// Keep UTF-8 conversion and plain-text formatting consistent across pages.
inline void updateText(Wt::WText* widget, const std::string& value) {
    widget->setText(Wt::WString::fromUTF8(value));
}
} // namespace ops
