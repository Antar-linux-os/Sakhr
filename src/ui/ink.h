#pragma once

#include <QRect>

#include <functional>

class QWidget;

namespace sakhr::ui {

// Where the ink actually is inside a widget, in the widget's own coordinates.
//
// Alignment flags are hard to read and impossible to eyeball in a test: the
// widget says Qt::AlignRight whether or not the layout direction mirrored it.
// Rendering the widget and looking at the pixels answers the question the person
// reading the screen asks, and it fails the day a mirrored alignment comes back.
QRect inkBounds(QWidget *widget);

// The pixels that change when `change` runs on the widget, in the widget's own
// coordinates. A line edit's frame and fill are ink too, so a check that wants
// to know where the *text* sits renders the widget twice, with and without it,
// and looks at what moved.
QRect inkChange(QWidget *widget, const std::function<void()> &change);

} // namespace sakhr::ui
