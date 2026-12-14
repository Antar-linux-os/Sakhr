#!/bin/sh
# Our own window frame, checked on a real X session: one bar, ours, three dots
# where the concept puts them, and no window manager decoration underneath.
#
#   tools/frame-probe.sh
#   SAKHR_SETTINGS=build/src/apps/settings/sakhr-settings tools/frame-probe.sh
#
# Prints one line per check and exits non-zero if any of them fails.
set -u

SAKHR_SETTINGS="${SAKHR_SETTINGS:-sakhr-settings}"
DISPLAY_NUM="${SAKHR_PROBE_DISPLAY:-:97}"
WORK="${TMPDIR:-/tmp}/sakhr-frame-$$"
FAILS=0

BAR="#D9DBDE"      # tokens: window-titlebar
DOT="#A8ADB3"      # tokens: window-titlebar-dot

mkdir -p "$WORK"
cleanup() {
    [ -n "${APP_PID:-}" ] && kill "$APP_PID" 2>/dev/null
    pkill -f "Xvfb $DISPLAY_NUM" 2>/dev/null
    pkill -f "openbox" 2>/dev/null
    rm -rf "$WORK"
}
trap cleanup EXIT INT TERM

pass() { echo "PASS  $1  $2"; }
fail() { echo "FAIL  $1  $2"; FAILS=$((FAILS + 1)); }

pixel() { # x y -> "r,g,b"
    convert "$WORK/window.png" -crop "1x1+$1+$2" -format '%[fx:int(255*r)],%[fx:int(255*g)],%[fx:int(255*b)]' info:-
}

Xvfb "$DISPLAY_NUM" -screen 0 1024x768x24 >"$WORK/xvfb.log" 2>&1 &
sleep 2
export DISPLAY="$DISPLAY_NUM"

mkdir -p "$HOME/.config/openbox"
cp "$(dirname "$0")/../data/openbox/rc.xml" "$HOME/.config/openbox/rc.xml"
openbox >"$WORK/openbox.log" 2>&1 &
sleep 2

"$SAKHR_SETTINGS" >"$WORK/app.log" 2>&1 &
APP_PID=$!

# Wait for the window instead of guessing a sleep. The app grew pages tonight and
# a loaded runner can take seconds to draw the first one; a fixed four seconds
# turned that into "no window on screen" with an empty log and nothing to go on.
WIN=""
for _ in 1 2 3 4 5 6 7 8 9 10; do
    WIN=$(xdotool search --class sakhr-settings 2>/dev/null | head -1)
    [ -n "$WIN" ] && break
    if ! kill -0 "$APP_PID" 2>/dev/null; then
        echo "the settings app exited before it drew a window:"; cat "$WORK/app.log"; exit 1
    fi
    sleep 2
done
if [ -z "$WIN" ]; then
    echo "no sakhr-settings window on screen after 20 seconds"
    echo "--- windows on the display ---"
    xwininfo -root -tree 2>&1 | head -20
    echo "--- the app's own output ---"
    cat "$WORK/app.log"
    exit 1
fi

# Capturing a mapped window can fail on a loaded runner while the compositor is
# still settling. One failed attempt used to fail the whole job, and a check that
# fails once in a while is a check people learn to ignore. Four attempts, every
# one of them logged, and the failure names the window it could not read.
CAPTURE_TRIES=4
attempt=1
captured=0
while [ "$attempt" -le "$CAPTURE_TRIES" ]; do
    if import -window "$WIN" "$WORK/window.png" 2>"$WORK/import-$attempt.log"; then
        if [ "$attempt" -gt 1 ]; then
            echo "retry   capture of window $WIN succeeded on attempt $attempt of $CAPTURE_TRIES"
        fi
        captured=1
        break
    fi
    echo "retry   capture of window $WIN failed on attempt $attempt of $CAPTURE_TRIES: $(head -1 "$WORK/import-$attempt.log" 2>/dev/null)"
    sleep 1
    attempt=$((attempt + 1))
done
if [ "$captured" -ne 1 ]; then
    echo "FAIL  capture  could not capture the sakhr-settings window $WIN after $CAPTURE_TRIES attempts"
    echo "--- the window, as X sees it ---"
    xwininfo -id "$WIN" 2>&1 | head -12
    echo "--- the app's own output ---"
    cat "$WORK/app.log"
    exit 1
fi

SIZE=$(identify -format '%wx%h' "$WORK/window.png")
W=${SIZE%x*}
H=${SIZE#*x}
echo "window: $SIZE"

# 1. The window manager did not put a frame around ours.
# The window manager may reparent the window (openbox always does), so the
# check is not "is there a parent" but "does the parent add anything": the
# frame has to be exactly the size of our window, which means no title bar and
# no border of its own around ours.
FRAME_ID=$(xwininfo -id "$WIN" -tree | grep -i "parent window id" | sed 's/.*id: //' | awk '{print $1}')
FRAME_SIZE=$(xwininfo -id "$FRAME_ID" 2>/dev/null | awk '/Width:/ {w=$2} /Height:/ {h=$2} END {print w"x"h}')
if [ "$FRAME_SIZE" = "$SIZE" ]; then
    pass "no-wm-frame" "the window manager frame is exactly our window ($FRAME_SIZE), no bar added"
else
    fail "no-wm-frame" "the window manager frame is $FRAME_SIZE around a $SIZE window: it is drawing a bar"
fi

EXTENTS=$(xprop -id "$WIN" _NET_FRAME_EXTENTS 2>/dev/null | sed 's/.*= //')
case "$EXTENTS" in
    *"not found"*|"") pass "no-extents" "the window manager reports no frame extents" ;;
    "0, 0, 0, 0") pass "no-extents" "frame extents are zero" ;;
    *) fail "no-extents" "_NET_FRAME_EXTENTS=$EXTENTS" ;;
esac

# 2. The bar is ours: the light grey of the token, at the top of the window.
TOP=$(pixel 8 6)
case "$TOP" in
    217,219,222) pass "bar-colour" "the bar is #D9DBDE" ;;
    *) fail "bar-colour" "the top of the window is $TOP, expected 217,219,222" ;;
esac

# 3. Nothing sits at the far left before the dots: openbox's application icon
#    would be exactly there.
LEFT=$(pixel 2 6)
case "$LEFT" in
    217,219,222) pass "no-app-icon" "the bar starts clean at the left edge" ;;
    *) fail "no-app-icon" "something is drawn at the left edge ($LEFT)" ;;
esac

# 4. Three marks in the bar at the left, and each one different: a line, a box and a cross,
#    the same nine-pixel glyphs the window manager's theme draws. The bar used to hold three
#    identical squares, so "three dots" is not the property - three *different* marks is, and
#    the probe counts the ink in each box rather than the ink in the row.
ink() {   # $1 = x of a 9x9 box, at the bar's vertical centre
    convert "$WORK/window.png" -crop "9x9+$1+12" txt:- | grep -c "$DOT"
}
GLYPH_MIN=$(ink 10)
GLYPH_MAX=$(ink 31)
GLYPH_CLOSE=$(ink 52)
echo "glyph_ink: minimise=$GLYPH_MIN maximise=$GLYPH_MAX close=$GLYPH_CLOSE"
if [ "$GLYPH_MIN" = "5" ]; then
    pass "glyph-minimise" "the minimise control is a five-pixel line"
else
    fail "glyph-minimise" "$GLYPH_MIN pixels of ink, expected 5 (a line)"
fi
if [ "$GLYPH_MAX" = "16" ]; then
    pass "glyph-maximise" "the maximise control is a five-pixel box outline"
else
    fail "glyph-maximise" "$GLYPH_MAX pixels of ink, expected 16 (a box)"
fi
if [ "$GLYPH_CLOSE" = "9" ]; then
    pass "glyph-close" "the close control is a cross"
else
    fail "glyph-close" "$GLYPH_CLOSE pixels of ink, expected 9 (a cross)"
fi
if [ "$GLYPH_MIN" != "$GLYPH_MAX" ] && [ "$GLYPH_MAX" != "$GLYPH_CLOSE" ]; then
    pass "glyphs-differ" "the three controls are three different marks"
else
    fail "glyphs-differ" "two controls draw the same number of pixels: they are the same mark"
fi

# 5. Only one bar: the body below it is not the bar colour.
BODY_Y=$(( H > 60 ? 60 : H - 5 ))
BODY=$(pixel 40 "$BODY_Y")
case "$BODY" in
    217,219,222) fail "one-bar" "the bar colour appears again at y=$BODY_Y: a second title bar" ;;
    *) pass "one-bar" "the body at y=$BODY_Y is $BODY, not a second bar" ;;
esac

# 6. The title sits at the right end of the bar, not at the left.
TITLE_LEFT=$(convert "$WORK/window.png" -crop "$((W / 2))x30+0+0" txt:- | grep -vc "$BAR")
TITLE_RIGHT=$(convert "$WORK/window.png" -crop "$((W / 2))x30+$((W / 2))+0" txt:- | grep -vc "$BAR")
if [ "$TITLE_RIGHT" -gt "$TITLE_LEFT" ]; then
    pass "title-right" "$TITLE_RIGHT ink pixels on the right half, $TITLE_LEFT on the left"
else
    fail "title-right" "$TITLE_RIGHT ink pixels right, $TITLE_LEFT left: the title is not at the right end"
fi

# 7. Resizing: the bottom-right corner changes both dimensions, the left edge
#    changes only the width.
size_of() { xdotool getwindowgeometry --shell "$WIN" | awk -F= '/^WIDTH=|^HEIGHT=/ {printf "%s ", $2}'; }
BEFORE=$(size_of)
timeout 10 xdotool mousemove --window "$WIN" $((W - 3)) $((H - 3)) mousedown 1 \
    mousemove_relative --sync 80 60 mouseup 1 2>/dev/null
sleep 1
AFTER=$(size_of)
set -- $BEFORE $AFTER
if [ "$3" -gt "$1" ] && [ "$4" -gt "$2" ]; then
    pass "resize-corner" "bottom-right drag: $BEFORE -> $AFTER"
else
    fail "resize-corner" "bottom-right drag did not resize: $BEFORE -> $AFTER"
fi

# Restore a known size, and put the window away from the screen edge so there
# is room to drag outwards.
timeout 5 xdotool windowsize "$WIN" 720 480 2>/dev/null
timeout 5 xdotool windowmove "$WIN" 150 120 2>/dev/null
sleep 1
BEFORE=$(size_of)
timeout 5 xdotool mousemove --window "$WIN" $((720 - 3)) $((480 / 2)) 2>/dev/null
sleep 0.5
timeout 5 xdotool mousedown 1 2>/dev/null
i=0
while [ $i -lt 8 ]; do
    timeout 5 xdotool mousemove_relative --sync 5 0 2>/dev/null
    sleep 0.1
    i=$((i + 1))
done
timeout 5 xdotool mouseup 1 2>/dev/null
sleep 1
AFTER=$(size_of)
set -- $BEFORE $AFTER
if [ "$3" -gt "$1" ] && [ "$4" -eq "$2" ]; then
    pass "resize-edge" "right edge drag: $BEFORE -> $AFTER (width only)"
else
    fail "resize-edge" "right edge drag: $BEFORE -> $AFTER, expected width only"
fi

# 6. The close dot closes the window, and the process goes with it.
# Tokens: titlebar-dot 9, dot-gap 12, dot-left 10, titlebar-height 34. The third
# dot from the left is the close one, as the concept draws them.
CLOSE_X=$((10 + 2 * (9 + 12) + 4))
CLOSE_Y=$((1 + 17))
timeout 5 xdotool mousemove --window "$WIN" "$CLOSE_X" "$CLOSE_Y" click 1 2>/dev/null
sleep 2
GONE=0
for _ in 1 2 3 4 5; do
    if ! xdotool search --class sakhr-settings >/dev/null 2>&1; then
        GONE=1
        break
    fi
    sleep 1
done
if [ "$GONE" = "1" ]; then
    pass "close-dot" "the close dot took the window off the screen"
else
    fail "close-dot" "the window is still there after a click on the close dot"
fi

if kill -0 "$APP_PID" 2>/dev/null; then
    fail "close-exits" "the process is still running after its last window closed"
else
    pass "close-exits" "the process ended with its window"
fi

# Keep the picture: the frame is a visual decision, and the artifact is what
# the review looks at.
cp "$WORK/window.png" ./shot-frame.png 2>/dev/null || true

echo
echo "failures: $FAILS"
[ "$FAILS" -eq 0 ] || exit 1
exit 0
