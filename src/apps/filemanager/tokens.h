#pragma once

#include <QColor>

#include "core/panetokens.h"

// The design tokens for the file manager window, copied from the mockup's own
// CSS (sakhr-design-tokens). Every value keeps the token's name, so a reviewer
// can hold this file next to the token file and check it line by line.
//
// Units are CSS px on the 1600x900 design screen. Qt takes whole pixels for
// fonts, so the token file's half pixels are rounded up (11.5 -> 12, 10.5 -> 11,
// 9.5 -> 10). Geometry (heights, widths, gaps, radii) is used exactly.
//
// Where the concept has no value, the decision and its reason are written next
// to the constant, and they are listed again in the report.

namespace sakhr::fm::tokens {

// ---- colours: windows, light gray -----------------------------------------
inline const QColor winBg{0xec, 0xee, 0xf0};             // win-bg
inline const QColor winBorder{0x9e, 0xa3, 0xa9};         // win-border
inline const QColor winText{0x2b, 0x2d, 0x30};           // win-text
inline const QColor titlebarBg{0xd9, 0xdb, 0xde};        // titlebar-bg
inline const QColor titlebarBorderBottom{0xb8, 0xbc, 0xc1}; // titlebar-border-bottom
inline const QColor titlebarTitle{0x3a, 0x3d, 0x41};     // titlebar-title
inline const QColor titlebarDot{0xa8, 0xad, 0xb3};       // titlebar-dot
inline const QColor toolbarBg{0xe3, 0xe5, 0xe8};         // toolbar-bg
inline const QColor toolbarBorderBottom{0xc2, 0xc6, 0xcb}; // toolbar-border-bottom
inline const QColor toolbarIcon{0x5c, 0x62, 0x6a};       // toolbar-icon
inline const QColor fieldBg = sakhr::pane::fieldFill;   // field-bg
inline const QColor fieldBorder = sakhr::pane::fieldBorder; // field-border
inline const QColor fieldText{0x33, 0x36, 0x3a};         // field-text
inline const QColor fieldPlaceholder{0x7a, 0x81, 0x89};  // field-placeholder
inline const QColor fieldIcon{0x7a, 0x81, 0x89};         // field-icon
inline const QColor sidebarBg{0xe2, 0xe4, 0xe7};         // sidebar-bg
inline const QColor sidebarBorder{0xc2, 0xc6, 0xcb};     // sidebar-border
inline const QColor sidebarHeading{0x6f, 0x75, 0x7d};    // sidebar-heading
inline const QColor sidebarItemText{0x3d, 0x41, 0x46};   // sidebar-item-text
inline const QColor sidebarItemIcon{0x5f, 0x65, 0x6d};   // sidebar-item-icon
inline const QColor sidebarItemSelectedBg{0xcf, 0xd3, 0xd8}; // sidebar-item-selected-bg
inline const QColor sidebarItemSelectedFg{0x23, 0x26, 0x2a}; // sidebar-item-selected-fg
inline const QColor gridBg = sakhr::pane::paneBg;       // grid-bg, the pane's
inline const QColor folderIcon{0x76, 0x7d, 0x85};        // folder-icon
inline const QColor fileIcon{0x76, 0x7d, 0x85};          // file-icon
inline const QColor cellLabel = sakhr::pane::rowLabel;  // cell-label, the pane row's

// Not in the token file: the concept never shows a hovered or selected cell,
// a scrollbar or an inline edit box. Each one below is the nearest value the
// concept already uses, so nothing new enters the palette.
inline const QColor cellHover{0xe6, 0xe8, 0xea};         // note-bg, the lightest surface
inline const QColor cellSelected{0xcf, 0xd3, 0xd8};      // sidebar-item-selected-bg
inline const QColor cellSelectedText{0x23, 0x26, 0x2a};  // sidebar-item-selected-fg
inline const QColor scrollHandle{0xc2, 0xc6, 0xcb};      // toolbar-border-bottom
inline const QColor disabledIcon{0xa8, 0xad, 0xb3};      // titlebar-dot
inline const QColor menuBg{0xf7, 0xf8, 0xf9};            // field-bg, the light popup surface
inline const QColor menuBorder{0xc2, 0xc6, 0xcb};        // field-border
inline const QColor menuSelectedBg{0xcf, 0xd3, 0xd8};    // sidebar-item-selected-bg

// ---- radii -----------------------------------------------------------------
constexpr int radiusWindow = 7;        // window
constexpr int radiusToolbarField = sakhr::pane::radiusField;  // toolbar-field
constexpr int radiusSidebarItem = 5;   // sidebar-item
constexpr int radiusTitlebarDot = 2;   // titlebar-dot
constexpr int radiusIconGlyph = 0;     // icon-glyph

// ---- fonts (pixel sizes) ---------------------------------------------------
constexpr int fontWindowTitle = 12;    // 11.5 window title
constexpr int fontPathField = 12;      // 11.5 path field
constexpr int fontSidebarItem = 12;    // 11.5 sidebar item
constexpr int fontCellLabel = 12;      // 11.5 cell label
constexpr int fontSearchText = 11;     // 10.5 fm search text
constexpr int fontSidebarHeading = 10; // 9.5 sidebar heading

// ---- window - shared -------------------------------------------------------
constexpr int titlebarHeight = 34;     // titlebar-height
constexpr int titlebarPadding = 12;    // titlebar-padding 0 12
constexpr int titlebarGap = 10;        // titlebar-gap
constexpr int titlebarDotSize = 9;     // titlebar-dots 9 x 9
constexpr int titlebarDotGap = 5;      // gap 5
constexpr int windowBorder = 1;        // window-border

// ---- window - file manager ------------------------------------------------
constexpr int defaultWindowWidth = 780;   // size 780 x 452
constexpr int defaultWindowHeight = 452;
constexpr int toolbarHeight = 40;         // toolbar-height
constexpr int toolbarPadding = 10;        // toolbar-padding 0 10
constexpr int toolbarGap = 8;             // toolbar-gap
constexpr int toolbarIconSize = 15;       // toolbar-icon
constexpr int pathFieldHeight = 26;       // path-field height 26
constexpr int pathFieldPadding = 10;      // padding 0 10
constexpr int searchFieldWidth = 130;     // search-field 130 x 26
constexpr int searchFieldPadding = 8;     // padding 0 8
constexpr int searchFieldGap = 6;         // gap 6
constexpr int searchFieldIcon = 12;       // icon 12
constexpr int sidebarWidth = 168;         // sidebar-width
constexpr int sidebarPaddingV = 9;        // sidebar-padding 9 7
constexpr int sidebarPaddingH = 7;
constexpr int sidebarHeadingPaddingTop = 6;    // sidebar-heading padding 6 8 4
constexpr int sidebarHeadingPaddingBottom = 4;
constexpr int sidebarHeadingPaddingH = 8;
constexpr int sidebarItemHeight = 26;     // sidebar-item height 26
constexpr int sidebarItemPadding = 8;     // padding 0 8
constexpr int sidebarItemGap = 8;         // gap 8
constexpr int sidebarItemIconSize = 14;   // icon 14
constexpr int gridPaddingV = 16;          // grid-padding 16 20
constexpr int gridPaddingH = 20;
constexpr int gridGapH = 24;              // grid-columns 3 equal, gap 24 12
constexpr int gridGapV = 12;
constexpr int cellGap = 6;                // cell-gap
constexpr int cellIcon = 42;              // cell-folder-icon 42 x 42
// The concept's four rows fill the body: 378 of body, 16 of padding top and
// bottom, three 12 gaps between four rows, so a row is (346 - 36) / 4 = 77.5.
constexpr int cellRowHeight = 78;

// The concept's grid is three equal columns at 780px wide. Any other width gets
// the same cell proportion, with a floor so cells never get narrower than the
// design's, and the columns always share the width equally.
constexpr int cellMinWidth = 166;

} // namespace sakhr::fm::tokens
