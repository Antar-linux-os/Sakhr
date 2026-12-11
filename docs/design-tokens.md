# صخر desktop mockup - design tokens
# source: the mockup's own CSS, values copied 1:1
# units: CSS px on a 1600x900 design screen. The delivered PNG was rendered at 1.5x (2400x1350), so image px = CSS px x 1.5

[COLORS - desktop]
bg-body                  #000000
screen-bg                #000000  flat, no gradient
vignette                 rgba(0,0,0,.40)  inset 0 0 200px 30px  (invisible on black, harmless)

[COLORS - bottom panel]
panel-bg                 #1c1e20
panel-border-top         #34373b
start-btn-bg             #2c2f32
start-btn-border         #3d4146
pinned-icon              #b4b9bf
task-bg                  #2a2d31
task-border              #3a3e43
task-icon                #b9bec4
task-label               #c6cbd1
clock-time               #e3e6e9
clock-date               #8f959b
tray-icon                #9aa0a6

[COLORS - start menu]
menu-bg                  #232528
menu-border              #373a3f
menu-name                #e7eaed
menu-version             #7f858b
search-bg                #2a2d31
search-border            #3b3f44
search-icon              #8d939a
search-placeholder       #868c93
row-icon                 #b6bbc1
row-label                #d3d7db
row-chevron              #767c83
row-selected-bg          rgba(255,255,255,.06)
menu-separator           #33363a
power-btn-bg             #2a2d31
power-btn-border         #363940
power-icon               #b9bec4
power-label              #a9aeb4

[COLORS - right icon column]
tile-icon                #c6cbd1
tile-label               #c9ced4
tile-selected-bg         rgba(255,255,255,.055)

[COLORS - windows, light gray]
win-bg                   #eceef0
win-border               #9ea3a9
win-text                 #2b2d30
titlebar-bg              #d9dbde
titlebar-border-bottom   #b8bcc1
titlebar-title           #3a3d41
titlebar-dot             #a8adb3
toolbar-bg               #e3e5e8
toolbar-border-bottom    #c2c6cb
toolbar-icon             #5c626a
field-bg                 #f7f8f9
field-border             #c2c6cb
field-text               #33363a
field-placeholder        #7a8189
field-icon               #7a8189
sidebar-bg               #e2e4e7
sidebar-border           #c2c6cb
sidebar-heading          #6f757d
sidebar-item-text        #3d4146
sidebar-item-icon        #5f656d
sidebar-item-selected-bg #cfd3d8
sidebar-item-selected-fg #23262a
grid-bg                  #f1f2f4
folder-icon              #767d85
file-icon                #767d85
cell-label               #33363a

[COLORS - settings pane]
pane-bg                  #f1f2f4
pane-title               #25282b
pane-subtitle            #6f757d
row-divider              #d5d8dc
row-label                #2c2f33
row-desc                 #6f757d
toggle-track             #b3b8be
toggle-knob              #ffffff
toggle-state             #4a4f55
slider-rail              #c6cad0
slider-fill              #6f757d
slider-knob              #ffffff
slider-knob-border       #8d939a
slider-marks             #6f757d
note-bg                  #e6e8ea
note-border              #cfd3d8
note-text                #4a4f55

[EMBLEM]
artwork                  his supplied mark: palm + waves inside a ring, grey on black (source file image-5c517d20.jpg)
emblem-grey-wallpaper    #949494  (the grey in his own file; wallpaper shows the artwork unchanged)
emblem-grey-start-btn    #cdd1d6  (same shape, lifted for the 26px button so it stays legible on #2c2f32)
emblem-alpha             taken from the artwork's own luminance (black -> transparent), so it drops onto any dark surface
panel-start-emblem       26 x 26 px inside the 44x34 start button
menu-header-emblem       26 x 26 px (still the bare palm crop from concept v3, unchanged)
usage                    wallpaper + start button; nowhere over a window, no extra copies

[RADII]
window                   7
titlebar-capsule         0   (square)
menu                     8 8 0 0
tile (right column)      8
start-btn                7
pinned-btn               6
task-btn                 6
menu-row                 6
menu-search              6
power-btn                6
toolbar-field            5
sidebar-item             5
note                     5
toggle-track             11
slider-rail              3
slider-knob              50%
titlebar-dot             2
icon-glyph               0

[SCREEN]
screen                   1600 x 900
render-scale             1.5  -> 2400 x 1350

[BOTTOM PANEL]
panel-height             46
panel-padding             0 12
start-btn                44 x 34
pinned-btn               32 x 34   gap 5
task-btn                 height 34, padding 0 11, gap 6
task-icon                16
clock-time               13
clock-date               10.5
tray-gap                 13
tray-icon                15

[RIGHT ICON COLUMN]
col-top                  74
col-right                12
col-width                92
tile-height              66
tile-gap                 8
tile-icon                24
tile-label               11

[START MENU]
menu-right               12
menu-bottom              46 (sits on panel)
menu-width               392
menu-padding             14 14 10
header-gap               9
header-padding           2 2 12
header-name              14.5  weight 600
header-version           9.5   letter-spacing .5
search-height            34
search-padding           0 10
search-gap               8
search-icon              14
search-placeholder       11.5
row-height               40
row-padding              0 10
row-gap                  11
row-icon                 17
row-label                12
row-chevron              13
separator                1px, margin 10 2
power-row-gap            6
power-btn                height 46, flex 1
power-icon               14
power-label              9.5

[WINDOW - shared]
titlebar-height          34
titlebar-padding         0 12
titlebar-gap             10
titlebar-title           11.5
titlebar-dots            9 x 9, gap 5
window-border            1
shadow                   0 20px 46px rgba(0,0,0,.55)

[WINDOW - file manager "الملفات — صخر"]
position                 left 80, top 140
size                     780 x 452
toolbar-height           40
toolbar-padding          0 10
toolbar-gap              8
toolbar-icon             15
path-field               flex 1, height 26, padding 0 10, text 11.5
search-field             130 x 26, padding 0 8, gap 6, icon 12, text 10.5
body-height              378
sidebar-width            168
sidebar-padding          9 7
sidebar-heading          9.5, padding 6 8 4
sidebar-item             height 26, padding 0 8, gap 8, icon 14, text 11.5
grid-padding             16 20
grid-columns             3 equal, gap 24 12
cell-gap                 6
cell-folder-icon         42 x 42
cell-label               11.5

[WINDOW - settings "الإعدادات — المظهر"]
position                 right 246, top 196
size                     470 x 330
body-height              296
sidebar-width            126
pane-padding             16 16 0
pane-title               13.5  weight 600
pane-subtitle            10
row-padding              9 0
row-label                11.5
row-desc                 10, line-height 1.45
toggle-row-margin-top    8
toggle-gap               9
toggle-track             42 x 22
toggle-knob              16, inset 3 (top 3 right 3)
toggle-state             10.5
slider-margin-top        10
slider-rail-height       5
slider-knob              17, offset top -6 right -7
slider-marks             9, space-between
note-padding             8 9
note-text                9.5, line-height 1.55

[SHADOWS]
window                   0 20px 46px rgba(0,0,0,.55)
menu                     0 20px 50px rgba(0,0,0,.5)
vignette                 inset 0 0 200px 30px rgba(0,0,0,.40)
toggle-knob              0 1px 2px rgba(0,0,0,.3)
slider-knob              0 1px 2px rgba(0,0,0,.25)
no blur, no backdrop, no transparency anywhere on window surfaces

[FONTS]
family                   "Noto Sans Arabic UI", "Noto Sans Arabic", sans-serif
resolved in the mockup   Noto Sans Arabic
smoothing                -webkit-font-smoothing: antialiased
weights                  400, 600 (600 only on menu header name and pane title)
sizes                    14.5 menu name
                         13.5 pane title
                         13   clock time
                         12   menu row label
                         11.5 window title, path field, sidebar item, cell label, search placeholder(fm), row label, task label
                         11   tile label
                         10.5 search placeholder(menu), toggle state, clock date, fm search text
                         10   pane subtitle, row desc
                         9.5  sidebar heading, menu version, power label, note
                         9    slider marks

[ICONS]
style                    stroke only, no fill
stroke-width             1.5
stroke-linecap            round
stroke-linejoin           round
viewBox                  0 0 24 24
color                    currentColor (inherits each element's color token above)

[WALLPAPER]
wallpaper-emblem-size    700 x 700 px
wallpaper-emblem-opacity 1   (full strength, exactly as his file)
wallpaper-emblem-color   his own grey #949494 on his own black field; no tint, no gradient
wallpaper-emblem-pos     centred on the 1600x900 screen (flex centre, both axes)
wallpaper-emblem-z       behind everything: first painted layer of the screen, under windows, menus and panel
wallpaper-emblem-count   exactly one

[LAYOUT DIRECTION]
direction                rtl
all ordered rows start at the right; sliders run right-to-left
