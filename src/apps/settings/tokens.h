#pragma once

#include <QColor>

#include "ui/tokens.h"
#include "core/panetokens.h"

// The Settings window's own values, from the mockup's CSS. The frame, the title
// bar and the sidebar come from ui/tokens.h; these are the content pane: the
// rows, the toggle, the slider and the note.
namespace sakhr::settings::tokens {

// The frame values this window shares with the file manager, taken from
// ui/tokens.h rather than copied: the window fill and border, its corner radii,
// and the category list's own colours, which are the sidebar's. A using
// directive would not be seen through a qualified `tokens::` lookup, so each one
// is named here.
inline const QColor &winBg = sakhr::ui::tokens::winBg;                    // win-bg
inline const QColor &winBorder = sakhr::ui::tokens::winBorder;            // win-border
inline const QColor &sidebarBg = sakhr::ui::tokens::sidebarBg;            // sidebar-bg
inline const QColor &sidebarBorder = sakhr::ui::tokens::sidebarBorder;    // sidebar-border
inline const QColor &sidebarItemText = sakhr::ui::tokens::sidebarItemText;
inline const QColor &sidebarItemIcon = sakhr::ui::tokens::sidebarItemIcon;
inline const QColor &sidebarItemSelectedBg = sakhr::ui::tokens::sidebarItemSelectedBg;
inline const QColor &sidebarItemSelectedFg = sakhr::ui::tokens::sidebarItemSelectedFg;
inline constexpr int radiusWindow = sakhr::ui::tokens::radiusWindow;     // window
inline constexpr int radiusField = sakhr::ui::tokens::radiusField;       // toolbar-field
inline constexpr int windowBorder = sakhr::ui::tokens::windowBorder;     // window-border

// ---- colours: settings pane ------------------------------------------------
inline const QColor &paneBg = sakhr::pane::paneBg;
inline const QColor &paneTitle = sakhr::pane::paneTitle;
inline const QColor &paneSubtitle = sakhr::pane::paneSubtitle;
inline const QColor &rowDivider = sakhr::pane::rowDivider;
inline const QColor &rowLabel = sakhr::pane::rowLabel;
inline const QColor &rowDesc = sakhr::pane::rowDesc;
inline const QColor toggleTrack{0xb3, 0xb8, 0xbe};       // toggle-track
inline const QColor toggleKnob{0xff, 0xff, 0xff};        // toggle-knob
inline const QColor toggleState{0x4a, 0x4f, 0x55};       // toggle-state
inline const QColor sliderRail{0xc6, 0xca, 0xd0};        // slider-rail
inline const QColor sliderFill{0x6f, 0x75, 0x7d};        // slider-fill
inline const QColor sliderKnob{0xff, 0xff, 0xff};        // slider-knob
inline const QColor sliderKnobBorder{0x8d, 0x93, 0x9a};  // slider-knob-border
inline const QColor sliderMarks{0x6f, 0x75, 0x7d};       // slider-marks
inline const QColor &noteBg = sakhr::pane::noteBg;
inline const QColor &noteBorder = sakhr::pane::noteBorder;
inline const QColor &noteText = sakhr::pane::noteText;

// The concept draws the switch only in its off state: light track, knob at the
// right. On, the track takes a full step darker (the slider's fill) and the knob
// goes left, so the two states read at a glance at 1:1 instead of relying on two
// greys a shade apart.
inline const QColor toggleTrackOn{0x6f, 0x75, 0x7d};

// ---- window ----------------------------------------------------------------
constexpr int windowWidth = 470;          // size 470 x 330
// The concept's window is 330 tall. At the token font sizes the pane needs
// more: an Arabic line box is about 1.7x the size, against the mockup's 1.35x,
// so the rows come out taller and the note would sit on the window's edge. 398
// is the height the tallest page asks for, so nothing is squeezed or clipped.
// The concept's page keeps its own rhythm; it just has a little more air below
// the note than the mockup does.
constexpr int windowHeight = 398;          // the concept's 330 + the room Arabic line boxes need
constexpr int bodyHeight = 296;            // body-height
constexpr int sidebarWidth = 126;          // sidebar-width

// ---- content pane ----------------------------------------------------------
constexpr int panePaddingV = sakhr::pane::panePaddingV;
constexpr int panePaddingH = sakhr::pane::panePaddingH;
constexpr int fontPaneTitle = sakhr::pane::fontPaneTitle;
constexpr int fontPaneSubtitle = sakhr::pane::fontPaneSubtitle;
constexpr int fontRowLabel = sakhr::pane::fontRowLabel;
constexpr int fontRowDesc = sakhr::pane::fontRowDesc;
constexpr int fontToggleState = 11;        // 10.5
constexpr int fontSliderMark = 10;         // 9
constexpr int fontNote = sakhr::pane::fontNote;
constexpr int rowPaddingV = sakhr::pane::rowPaddingV;
constexpr int toggleRowMarginTop = 8;      // toggle-row-margin-top 8
constexpr int toggleGap = 9;               // toggle-gap 9
constexpr int toggleTrackWidth = 42;       // toggle-track 42 x 22
constexpr int toggleTrackHeight = 22;
constexpr int toggleKnobSize = 16;         // toggle-knob 16, inset 3
constexpr int toggleKnobInset = 3;
constexpr int sliderMarginTop = 10;        // slider-margin-top 10
constexpr int sliderRailHeight = 5;        // slider-rail-height 5
constexpr int sliderKnobSize = 17;         // slider-knob 17
constexpr int sliderMarkHeight = 18;       // the marks sit under the rail, full line box
constexpr int notePaddingV = sakhr::pane::notePaddingV;
constexpr int notePaddingH = sakhr::pane::notePaddingH;
constexpr int noteMarginTop = 14;

// ---- category list ---------------------------------------------------------
constexpr int categoryItemHeight = sakhr::pane::categoryItemHeight;
constexpr int categoryItemPadding = sakhr::pane::categoryItemPadding;
constexpr int categoryItemGap = sakhr::pane::categoryItemGap;
constexpr int categoryItemIcon = 14;

} // namespace sakhr::settings::tokens
