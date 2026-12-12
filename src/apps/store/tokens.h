#pragma once

#include <QColor>

#include "ui/tokens.h"
#include "core/panetokens.h"

// المتجر's window values. The pane tokens are not here any more: they come from
// core/panetokens.h, the one copy the settings window and the file manager read
// too, so a row is the same height in all three.
namespace sakhr::store::tokens {

inline const QColor winBg = sakhr::ui::tokens::winBg;
inline const QColor winBorder = sakhr::ui::tokens::winBorder;
inline const QColor sidebarBg = sakhr::ui::tokens::sidebarBg;
inline const QColor sidebarBorder = sakhr::ui::tokens::sidebarBorder;
inline const QColor sidebarItemSelectedBg = sakhr::ui::tokens::sidebarItemSelectedBg;
inline const QColor sidebarItemSelectedFg = sakhr::ui::tokens::sidebarItemSelectedFg;
inline const QColor sidebarItemText = sakhr::ui::tokens::sidebarItemText;
inline const QColor sidebarItemIcon = sakhr::ui::tokens::sidebarItemIcon;
inline const QColor rowDivider = sakhr::pane::rowDivider;
inline const QColor noteBg = sakhr::pane::noteBg;

constexpr int windowWidth = 620;
constexpr int windowHeight = 440;
constexpr int sidebarWidth = 150;
constexpr int panePaddingH = sakhr::pane::panePaddingH;
constexpr int panePaddingV = sakhr::pane::panePaddingV;
constexpr int rowPaddingV = sakhr::pane::rowPaddingV;
constexpr int categoryItemHeight = sakhr::pane::categoryItemHeight;
constexpr int categoryItemPadding = sakhr::pane::categoryItemPadding;

constexpr int fontPaneTitle = sakhr::pane::fontPaneTitle;
constexpr int fontPaneSubtitle = sakhr::pane::fontPaneSubtitle;
constexpr int fontRowLabel = sakhr::pane::fontRowLabel;
constexpr int fontRowDesc = sakhr::pane::fontRowDesc;
constexpr int fontNote = sakhr::pane::fontNote;

inline const QColor paneTitle = sakhr::pane::paneTitle;
inline const QColor paneSubtitle = sakhr::pane::paneSubtitle;
inline const QColor paneBg = sakhr::pane::paneBg;
inline const QColor rowLabel = sakhr::pane::rowLabel;
inline const QColor rowDesc = sakhr::pane::rowDesc;
inline const QColor noteText = sakhr::pane::noteText;

} // namespace sakhr::store::tokens
