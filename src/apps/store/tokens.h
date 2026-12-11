#pragma once

#include <QColor>

#include "ui/tokens.h"

// المتجر's own pane values. They mirror src/apps/settings/tokens.h, because the
// two windows are read one after the other and a row that is a different height
// in one of them reads as a different program. The honest follow-up is one
// shared pane-token header for both apps; until then this file is the second
// copy and it says so.
namespace sakhr::store::tokens {

inline const QColor winBg = sakhr::ui::tokens::winBg;
inline const QColor winBorder = sakhr::ui::tokens::winBorder;
inline const QColor sidebarBg = sakhr::ui::tokens::sidebarBg;
inline const QColor sidebarBorder = sakhr::ui::tokens::sidebarBorder;
inline const QColor sidebarItemSelectedBg = sakhr::ui::tokens::sidebarItemSelectedBg;
inline const QColor sidebarItemSelectedFg = sakhr::ui::tokens::sidebarItemSelectedFg;
inline const QColor sidebarItemText = sakhr::ui::tokens::sidebarItemText;
inline const QColor sidebarItemIcon = sakhr::ui::tokens::sidebarItemIcon;
inline const QColor rowDivider{0xd5, 0xd8, 0xdc};
inline const QColor noteBg{0xe6, 0xe8, 0xea};

constexpr int windowWidth = 620;
constexpr int windowHeight = 440;
constexpr int sidebarWidth = 150;
constexpr int panePaddingH = 16;
constexpr int panePaddingV = 14;
constexpr int rowPaddingV = 6;
constexpr int categoryItemHeight = 26;
constexpr int categoryItemPadding = 8;

constexpr int fontPaneTitle = 15;
constexpr int fontPaneSubtitle = 11;
constexpr int fontRowLabel = 12;
constexpr int fontRowDesc = 10;
constexpr int fontNote = 10;

inline const QColor paneTitle{0x2f, 0x33, 0x38};
inline const QColor paneSubtitle{0x7b, 0x81, 0x88};
inline const QColor paneBg{0xf1, 0xf2, 0xf4};
inline const QColor rowLabel{0x33, 0x36, 0x3a};
inline const QColor rowDesc{0x76, 0x7c, 0x83};
inline const QColor noteText{0x53, 0x58, 0x5e};

} // namespace sakhr::store::tokens
