#pragma once

#include <QColor>

#include "core/fieldchrome.h"
#include "core/panetokens.h"

// Like the store: no pane values of its own. The colours and row metrics are
// core/panetokens.h, the field stylesheets are core/fieldchrome.h, and what is
// left here is this window's own size.
namespace sakhr::taskmanager::tokens {

inline const QColor paneBg = sakhr::pane::paneBg;
inline const QColor paneTitle = sakhr::pane::paneTitle;
inline const QColor rowLabel = sakhr::pane::rowLabel;
inline const QColor rowDesc = sakhr::pane::rowDesc;
inline const QColor rowDivider = sakhr::pane::rowDivider;
inline const QColor noteText = sakhr::pane::noteText;
inline const QColor noteBg = sakhr::pane::noteBg;
inline const QColor fieldBorder = sakhr::pane::fieldBorder;

constexpr int panePaddingH = sakhr::pane::panePaddingH;
constexpr int panePaddingV = sakhr::pane::panePaddingV;
constexpr int rowPaddingV = sakhr::pane::rowPaddingV;
constexpr int fontRowLabel = sakhr::pane::fontRowLabel;
constexpr int fontRowDesc = sakhr::pane::fontRowDesc;
constexpr int fontNote = sakhr::pane::fontNote;

// Sized for a long list of short rows: wider than the store, because a command
// line is longer than a package name.
constexpr int windowWidth = 760;
constexpr int windowHeight = 540;

// The columns, in the order they are read from the right: the process, then what
// it is using, then the button at the far left.
// Two data columns of the same width, and a gap wide enough that the
// percentage never touches the button beside it.
constexpr int columnData = 120;
constexpr int columnGap = 18;
constexpr int columnButton = 64;

// The filter field above the columns.
constexpr int filterHeight = 28;
constexpr int filterGap = 10;

} // namespace sakhr::taskmanager::tokens
