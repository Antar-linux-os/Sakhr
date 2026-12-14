#pragma once

#include <QColor>

#include "core/fieldchrome.h"
#include "core/panetokens.h"

// The store has no pane values of its own. The colours and the row metrics are
// core/panetokens.h — the same ones the settings window draws with — and the
// two field stylesheets are core/fieldchrome.h. What is left here is the store's
// own window size, and the short names its code reads them by, aliased the way
// the settings window aliases them.
namespace sakhr::store::tokens {

inline const QColor &paneBg = sakhr::pane::paneBg;
inline const QColor &paneTitle = sakhr::pane::paneTitle;
inline const QColor &rowLabel = sakhr::pane::rowLabel;
inline const QColor &rowDesc = sakhr::pane::rowDesc;
inline const QColor &rowDivider = sakhr::pane::rowDivider;
inline const QColor &noteText = sakhr::pane::noteText;

constexpr int panePaddingH = sakhr::pane::panePaddingH;
constexpr int panePaddingV = sakhr::pane::panePaddingV;
constexpr int rowPaddingV = sakhr::pane::rowPaddingV;
constexpr int fontRowLabel = sakhr::pane::fontRowLabel;
constexpr int fontRowDesc = sakhr::pane::fontRowDesc;
constexpr int fontNote = sakhr::pane::fontNote;

// The store's own window, which is not a pane token: it is sized for a list of
// rows and two tabs, not for the settings pages.
constexpr int windowWidth = 620;
constexpr int windowHeight = 440;

} // namespace sakhr::store::tokens
