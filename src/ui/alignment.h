#pragma once

#include <Qt>

// Alignment for text that must sit at the physical right of its box.
//
// Qt mirrors Qt::AlignRight to the visual left when the widget's layout
// direction is right-to-left, which is not what a row wants: the row's column is
// already on the right of the window, so a mirrored label puts its text at the
// far end of that column. Qt::AlignAbsolute turns the mirroring off, and these
// two helpers are the only place that decision is made, so an app cannot get it
// wrong by typing the flags itself.
namespace sakhr::ui {

constexpr Qt::Alignment rightTop()
{
    return Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignTop;
}

constexpr Qt::Alignment rightMiddle()
{
    return Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignVCenter;
}

} // namespace sakhr::ui
