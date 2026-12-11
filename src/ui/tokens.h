#pragma once

#include <QColor>

// The values the two windows of the shell share: the light grey frame, the
// title bar with its three dots, and the surface the dialogs wear. They come
// from the mockup's own CSS (sakhr-design-tokens), with the token name kept
// beside each one. A window that is not ours wears the openbox theme; a window
// that is ours is drawn here, so both of ours are drawn from this file.
namespace sakhr::ui::tokens {

// ---- colours: windows, light gray -----------------------------------------
inline const QColor winBg{0xec, 0xee, 0xf0};             // win-bg
inline const QColor winBorder{0x9e, 0xa3, 0xa9};         // win-border
inline const QColor winText{0x2b, 0x2d, 0x30};           // win-text
inline const QColor titlebarBg{0xd9, 0xdb, 0xde};        // titlebar-bg
inline const QColor titlebarBorderBottom{0xb8, 0xbc, 0xc1}; // titlebar-border-bottom
inline const QColor titlebarTitle{0x3a, 0x3d, 0x41};     // titlebar-title
inline const QColor titlebarDot{0xa8, 0xad, 0xb3};       // titlebar-dot
inline const QColor toolbarBg{0xe3, 0xe5, 0xe8};         // toolbar-bg
inline const QColor fieldBg{0xf7, 0xf8, 0xf9};           // field-bg
inline const QColor fieldBorder{0xc2, 0xc6, 0xcb};       // field-border
inline const QColor fieldText{0x33, 0x36, 0x3a};         // field-text
inline const QColor fieldPlaceholder{0x7a, 0x81, 0x89};  // field-placeholder
inline const QColor gridBg{0xf1, 0xf2, 0xf4};            // grid-bg / pane-bg
inline const QColor sidebarBg{0xe2, 0xe4, 0xe7};         // sidebar-bg
inline const QColor sidebarBorder{0xc2, 0xc6, 0xcb};     // sidebar-border
inline const QColor sidebarHeading{0x6f, 0x75, 0x7d};    // sidebar-heading
inline const QColor sidebarItemText{0x3d, 0x41, 0x46};   // sidebar-item-text
inline const QColor sidebarItemIcon{0x5f, 0x65, 0x6d};   // sidebar-item-icon
inline const QColor sidebarItemSelectedBg{0xcf, 0xd3, 0xd8}; // sidebar-item-selected-bg
inline const QColor sidebarItemSelectedFg{0x23, 0x26, 0x2a}; // sidebar-item-selected-fg

// ---- radii -----------------------------------------------------------------
constexpr int radiusWindow = 7;        // window
constexpr int radiusField = 5;         // toolbar-field, sidebar-item
constexpr int radiusDot = 2;           // titlebar-dot

// ---- fonts (pixel sizes; the token file's halves are rounded up) -----------
constexpr int fontWindowTitle = 12;    // 11.5 window title
constexpr int fontField = 12;          // 11.5 path field, sidebar item

// ---- window - shared -------------------------------------------------------
constexpr int titlebarHeight = 34;     // titlebar-height
constexpr int titlebarPadding = 12;    // titlebar-padding 0 12
constexpr int titlebarDotSize = 9;     // titlebar-dots 9 x 9
constexpr int titlebarDotGap = 5;      // gap 5
constexpr int windowBorder = 1;        // window-border

} // namespace sakhr::ui::tokens
