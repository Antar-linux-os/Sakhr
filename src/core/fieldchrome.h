#pragma once

#include <QString>

#include "core/panetokens.h"

// The two stylesheets every window needs for a field. They were typed out three
// times, and the copies had already drifted by a shade, so they are built from
// the pane tokens here instead: one place, one set of hex values.
namespace sakhr::pane {

// A button: the field's fill and border, lighter under the pointer, one step
// darker while it is held.
inline QString buttonChrome()
{
    return QStringLiteral(
               "QPushButton { background: %1; border: 1px solid %2; border-radius: %3px; }"
               "QPushButton:hover { background: %4; }"
               "QPushButton:pressed { background: %5; }")
        .arg(fieldFill.name(), fieldBorder.name())
        .arg(radiusField)
        .arg(fieldHover.name(), fieldPressed.name());
}

// A button that ends something. The same shape as every other field, filled
// dark instead of outlined, so a pair of choices does not read as two equal
// ones. No red: this palette has never had one, and the weight is enough.
inline QString destructiveButtonChrome()
{
    return QStringLiteral(
               "QPushButton { background: %1; border: 1px solid %1; border-radius: %2px;"
               " color: %3; }"
               "QPushButton:hover { background: %4; border-color: %4; }"
               "QPushButton:pressed { background: %5; border-color: %5; }")
        .arg(rowLabel.name())
        .arg(radiusField)
        .arg(paneBg.name())
        .arg(QColor(0x3a, 0x3e, 0x43).name(), QColor(0x20, 0x23, 0x26).name());
}

// An input: the same fill, border and radius, with the text colour the pane's
// rows use so a typed value reads like a value.
inline QString inputChrome()
{
    return QStringLiteral(
               "QLineEdit { background: %1; border: 1px solid %2; border-radius: %3px; "
               "color: %4; padding: 0 8px; }")
        .arg(fieldFill.name(), fieldBorder.name())
        .arg(radiusField)
        .arg(rowLabel.name());
}

} // namespace sakhr::pane
