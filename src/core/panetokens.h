#pragma once

#include <QColor>

// The content pane, one copy for every window that draws one: المتجر, the
// settings window and the file manager. The values are the settings window's,
// because that window was drawn from the concept; the other two move to them
// rather than keeping a second set a shade apart.
//
// Colours and integers only. Nothing here needs a widget, so including it costs
// an app nothing and core stays free of them: the stylesheets that use these
// values live in core/fieldchrome.h, which is also plain strings.
namespace sakhr::pane {

// ---- colours: the pane -----------------------------------------------------
inline const QColor paneBg{0xf1, 0xf2, 0xf4};            // pane-bg
inline const QColor paneTitle{0x25, 0x28, 0x2b};         // pane-title
inline const QColor paneSubtitle{0x6f, 0x75, 0x7d};      // pane-subtitle
inline const QColor rowDivider{0xd5, 0xd8, 0xdc};        // row-divider
inline const QColor rowLabel{0x2c, 0x2f, 0x33};          // row-label
inline const QColor rowDesc{0x6f, 0x75, 0x7d};           // row-desc
inline const QColor noteBg{0xe6, 0xe8, 0xea};            // note-bg
inline const QColor noteBorder{0xcf, 0xd3, 0xd8};        // note-border
inline const QColor noteText{0x4a, 0x4f, 0x55};          // note-text

// ---- the field: a button, an input, the same chrome ------------------------
inline const QColor fieldFill{0xf7, 0xf8, 0xf9};         // field-bg
inline const QColor fieldBorder{0xc2, 0xc6, 0xcb};       // field-border
inline const QColor fieldHover{0xff, 0xff, 0xff};
inline const QColor fieldPressed{0xe6, 0xe8, 0xea};      // note-bg, the one step darker
inline constexpr int radiusField = 5;                    // toolbar-field

// ---- metrics: the pane -----------------------------------------------------
inline constexpr int panePaddingH = 16;                  // pane-padding 16 16 0
inline constexpr int panePaddingV = 16;
inline constexpr int rowPaddingV = 9;                    // row-padding 9 0
inline constexpr int fontPaneTitle = 14;                 // 13.5, weight 600
inline constexpr int fontPaneSubtitle = 10;
inline constexpr int fontRowLabel = 12;                  // 11.5
inline constexpr int fontRowDesc = 10;
inline constexpr int fontNote = 10;                      // 9.5
inline constexpr int notePaddingH = 9;                   // note-padding 8 9
inline constexpr int notePaddingV = 8;
inline constexpr int categoryItemHeight = 26;
inline constexpr int categoryItemPadding = 8;
inline constexpr int categoryItemGap = 8;

} // namespace sakhr::pane
