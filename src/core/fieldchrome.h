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
