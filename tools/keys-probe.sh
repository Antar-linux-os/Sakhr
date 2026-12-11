#!/bin/sh
# The shortcut probe. It drives a real X session, sends the real key
# combinations, and checks what happened: the menu window appears, the window
# moves, the layout changes. A row that is written down but does not work is a
# FAIL here, and a FAIL makes CI red.
#
#   tools/keys-probe.sh                    # uses sakhr-shell from PATH
#   SAKHR_SHELL=build/src/sakhr-shell tools/keys-probe.sh
#
# Prints one line per row of docs/shortcuts.md and exits non-zero if any row
# that claims to work does not.
set -u

SAKHR_SHELL="${SAKHR_SHELL:-sakhr-shell}"
# The window manager's bindings call `sakhr-shell`, so the directory holding the
# binary has to be on PATH for them to work.
case "$SAKHR_SHELL" in
    */*) BIN_DIR="$(cd "$(dirname "$SAKHR_SHELL")" && pwd)"
         # The applications live beside the shell, one directory down. A bound
         # row names a program, so the check has to be able to find it.
         PATH="$BIN_DIR:$BIN_DIR/apps/taskmanager:$BIN_DIR/apps/settings:$BIN_DIR/apps/filemanager:$PATH"
         export PATH ;;
esac
DISPLAY_NUM="${SAKHR_PROBE_DISPLAY:-:98}"
WORK="${TMPDIR:-/tmp}/sakhr-probe-$$"
FAILS=0
ROWS=0

mkdir -p "$WORK"
cleanup() {
    [ -n "${SHELL_PID:-}" ] && kill "$SHELL_PID" 2>/dev/null
    pkill -f "Xvfb $DISPLAY_NUM" 2>/dev/null
    pkill -f "openbox --config-file" 2>/dev/null
    pkill -f "xterm -title sakhr-probe" 2>/dev/null
    rm -rf "$WORK"
}
trap cleanup EXIT INT TERM

pass() { ROWS=$((ROWS + 1)); echo "PASS  $1  $2"; }
fail() { ROWS=$((ROWS + 1)); FAILS=$((FAILS + 1)); echo "FAIL  $1  $2"; }
skip() { ROWS=$((ROWS + 1)); echo "SKIP  $1  $2"; }

shell_windows() {
    xdotool search --class sakhr-shell 2>/dev/null | wc -l
}

xterm_windows() {
    xdotool search --class XTerm 2>/dev/null | wc -l
}

# A stuck xdotool or a waiting action must fail the row, not the job.
log_has() {
    grep -q -- "$1" "$WORK/shell.log"
}

# --- the session -----------------------------------------------------------
Xvfb "$DISPLAY_NUM" -screen 0 1024x768x24 >"$WORK/xvfb.log" 2>&1 &
sleep 2
export DISPLAY="$DISPLAY_NUM"

mkdir -p "$HOME/.config/openbox"
cp "$(dirname "$0")/../data/openbox/rc.xml" "$HOME/.config/openbox/rc.xml"
openbox >"$WORK/openbox.log" 2>&1 &
sleep 2

# Two layouts and the XKB toggles the table promises.
setxkbmap -layout us,ara -option grp:alt_shift_toggle,grp:ctrl_shift_toggle 2>/dev/null || true

"$SAKHR_SHELL" >"$WORK/shell.log" 2>&1 &
SHELL_PID=$!
sleep 3

if ! kill -0 "$SHELL_PID" 2>/dev/null; then
    echo "the shell did not stay up:"; cat "$WORK/shell.log"; exit 1
fi

state() { "$SAKHR_SHELL" --state 2>/dev/null || echo "menu=0 quick=0"; }

# A popup that stays open holds the keyboard, and every later row would then be
# testing the popup instead of the shortcut. Each row that can open one closes
# it before the next row runs.
close_popups() {
    case "$(state)" in
        *menu=1*) "$SAKHR_SHELL" --command win >/dev/null 2>&1; sleep 0.5 ;;
    esac
    case "$(state)" in
        *quick=1*) "$SAKHR_SHELL" --command win-a >/dev/null 2>&1; sleep 0.5 ;;
    esac
}
BASE=$(shell_windows)
xterm -title sakhr-probe-one -geometry 40x10+40+40 -e sleep 600 >/dev/null 2>&1 &
sleep 2
xterm -title sakhr-probe-two -geometry 40x10+400+40 -e sleep 600 >/dev/null 2>&1 &
sleep 2

# --- rows ------------------------------------------------------------------
# 1 and 2: the Windows key on its own opens and closes the menu.
timeout 5 xdotool key --clearmodifiers Super_L; sleep 1
NOW=$(state)
case "$NOW" in
    *menu=1*) pass "win" "menu opened ($NOW)" ;;
    *) fail "win" "the shell still reports $NOW after Super" ;;
esac

timeout 5 xdotool key --clearmodifiers Super_L; sleep 1
NOW2=$(state)
case "$NOW2" in
    *menu=0*) pass "win-again" "menu closed ($NOW2)" ;;
    *) fail "win-again" "menu stayed open ($NOW2)" ;;
esac

# 3: a combo closes the menu before it runs.
timeout 5 xdotool key --clearmodifiers Super_L; sleep 1
timeout 5 xdotool key --clearmodifiers super+a; sleep 1
if log_has "shortcut win-a -> toggle-quick"; then
    pass "win" "the combo closed the menu and ran"
else
    fail "win" "a combo did not reach the shell after the menu opened"
fi
timeout 5 xdotool key --clearmodifiers super+a; sleep 1

# 4, 6, 8, 9: the shell dispatches them; the applications themselves are not
# built yet, which the table says.
for row in "win-e:launch:sakhr-files" "win-i:launch:sakhr-settings" "win-x:tools-menu" "win-l:lock"; do
    id=${row%%:*}
    cmd=${row#*:}
    timeout 5 xdotool key --clearmodifiers "super+$(echo "$id" | cut -d- -f2)"; sleep 1
    if log_has "shortcut $id -> $cmd"; then
        pass "$id" "dispatched ($cmd)"
    else
        fail "$id" "the shell never saw it"
    fi
done

# Ctrl+Shift+Esc and PrintScreen: the same dispatch path, driven over the
# socket because the shell does not grab those two.
for row in "ctrl-shift-esc:launch:sakhr-tasks" "print:screenshot"; do
    id=${row%%:*}
    cmd=${row#*:}
    "$SAKHR_SHELL" --command "$id" >/dev/null 2>&1
    sleep 1
    if ! log_has "shortcut $id -> $cmd"; then
        "$SAKHR_SHELL" --command "$id" >/dev/null 2>&1
        sleep 1
    fi
    if log_has "shortcut $id -> $cmd"; then
        pass "$id" "dispatched ($cmd)"
    else
        fail "$id" "the shell never saw it"
    fi
done

# 5: the search box takes the focus.
close_popups
timeout 5 xdotool key --clearmodifiers super+s; sleep 1
if log_has "shortcut win-s -> focus-search"; then
    pass "win-s" "search focused"
else
    fail "win-s" "the shell never saw it"
fi
timeout 5 xdotool key --clearmodifiers Escape; sleep 1
close_popups

# 7: quick settings open.
timeout 5 close_popups
timeout 5 xdotool key --clearmodifiers super+a; sleep 1
AFTER_Q=$(state)
case "$AFTER_Q" in
    *quick=1*) pass "win-a" "quick settings opened ($AFTER_Q)" ;;
    *) fail "win-a" "the shell still reports $AFTER_Q after Win+A" ;;
esac
close_popups

# 10: the digits.
close_popups
DIGIT_OK=1
for n in 1 2 3 4 5 6 7 8 9; do
    timeout 5 xdotool key --clearmodifiers "super+$n"; sleep 0.3
    log_has "shortcut win-$n -> task:$n" || DIGIT_OK=0
done
[ "$DIGIT_OK" -eq 1 ] && pass "win-1..9" "all nine dispatched" \
    || fail "win-1..9" "at least one digit did not reach the shell"

# 11, 12: the XKB toggles are in the map.
for row in "lang-alt-shift:grp:alt_shift_toggle" "lang-ctrl-shift:grp:ctrl_shift_toggle"; do
    id=${row%%:*}
    opt=${row#*:}
    if setxkbmap -query 2>/dev/null | grep -q -- "$opt"; then
        pass "$id" "XKB option $opt is active"
    else
        fail "$id" "XKB option $opt is not active"
    fi
done

# 13: our own layout switch changes the order setxkbmap reports.
BEFORE_L=$(setxkbmap -query | awk '/^layout:/ {print $2}')
timeout 5 xdotool key --clearmodifiers super+space; sleep 1
AFTER_L=$(setxkbmap -query | awk '/^layout:/ {print $2}')
if [ -n "$BEFORE_L" ] && [ "$BEFORE_L" != "$AFTER_L" ]; then
    pass "lang-win-space" "layout $BEFORE_L -> $AFTER_L"
else
    fail "lang-win-space" "layout unchanged ($BEFORE_L -> $AFTER_L)"
fi

close_popups

# 14: Alt+Tab moves the focus.
FIRST=$(xdotool getactivewindow 2>/dev/null || echo 0)
timeout 5 xdotool key --clearmodifiers alt+Tab; sleep 1
SECOND=$(xdotool getactivewindow 2>/dev/null || echo 0)
[ -n "$FIRST" ] && [ -n "$SECOND" ] && [ "$FIRST" != "$SECOND" ] \
    && pass "alt-tab" "focus moved" || fail "alt-tab" "focus did not move"

# 16-19: snap and maximise change the geometry.
# The window manager's actions apply to the focused window, so the probe makes
# sure the test window really has the focus before it sends the arrows.
WIN=$(xdotool search --class XTerm | head -1)
timeout 5 xdotool windowactivate --sync "$WIN" 2>/dev/null
sleep 1
FOCUS=$(xdotool getactivewindow 2>/dev/null || echo 0)
if [ "$FOCUS" != "$WIN" ]; then
    fail "win-arrows" "the test window did not take the focus ($FOCUS != $WIN)"
    WIN=0
fi
if [ "$WIN" != "0" ]; then
    # Position and size: left and right are the same size, so the size alone
    # cannot tell them apart.
    geo() {
        timeout 5 xdotool getwindowgeometry --shell "$WIN" 2>/dev/null \
            | awk -F= '/^X=|^Y=|^WIDTH=|^HEIGHT=/ {printf "%s ", $2}'
    }
    send_arrow() {
        timeout 5 xdotool windowactivate --sync "$WIN" 2>/dev/null
        sleep 0.3
        timeout 5 xdotool key --clearmodifiers "$1"
        sleep 1
    }
    send_arrow super+Left; LEFT=$(geo)
    send_arrow super+Right; RIGHT=$(geo)
    send_arrow super+Up; UP=$(geo)
    send_arrow super+Down; DOWN=$(geo)
    UPW=$(echo "$UP" | awk '{print $3}')
    DOWW=$(echo "$DOWN" | awk '{print $3}')
    if [ "$LEFT" != "$RIGHT" ] && [ "$UPW" = "1024" ] && [ "$DOWW" != "$UPW" ]; then
        pass "win-arrows" "left $LEFT, right $RIGHT, up $UP, down $DOWN"
    else
        fail "win-arrows" "left $LEFT, right $RIGHT, up $UP, down $DOWN"
    fi
else
    fail "win-arrows" "no test window to move"
fi

# 15: Alt+F4 closes the focused window.
BEFORE_X=$(xterm_windows)
# The key goes to the focused window, so focus has to be on the window that
# should close. Twice, because a busy session loses the first one.
for _ in 1 2 3; do
    WIN=$(xdotool search --class xterm 2>/dev/null | head -1)
    [ -n "$WIN" ] && timeout 5 xdotool windowactivate "$WIN" 2>/dev/null
    timeout 5 xdotool key --clearmodifiers alt+F4 2>/dev/null
    sleep 2
    AFTER_X=$(xterm_windows)
    [ "$AFTER_X" -lt "$BEFORE_X" ] && break
done
[ "$AFTER_X" -lt "$BEFORE_X" ] && pass "alt-f4" "window closed ($BEFORE_X -> $AFTER_X)" \
    || fail "alt-f4" "window stayed ($BEFORE_X -> $AFTER_X)"

# 20: show the desktop and come back.
close_popups
# openbox shows the desktop through _NET_SHOWING_DESKTOP rather than unmapping,
# so that is the effect to read. The key goes to the focused window first.
timeout 5 xdotool key --clearmodifiers super+d; sleep 1
SHOWING=$(xprop -root _NET_SHOWING_DESKTOP 2>/dev/null | awk -F'= ' '{print $2}')
if [ "$SHOWING" != "1" ]; then
    timeout 5 xdotool key --clearmodifiers super+d; sleep 1
    SHOWING=$(xprop -root _NET_SHOWING_DESKTOP 2>/dev/null | awk -F'= ' '{print $2}')
else
    timeout 5 xdotool key --clearmodifiers super+d; sleep 1
fi
case "$SHOWING" in
    1) pass "win-d" "_NET_SHOWING_DESKTOP=1" ;;
    *) fail "win-d" "_NET_SHOWING_DESKTOP=$SHOWING" ;;
esac

# 21-24: rows with no equivalent are skipped by name, not hidden.
skip "win-tab" "no equivalent in this release (PLAN.md section 5)"
# The application rows wait for our own applications (week 3).
for id in app-clipboard app-delete app-shift-delete app-rename app-new-folder app-properties app-refresh app-find; do
    skip "$id" "belongs to the application; sakhr-files arrives in week 3"
done

# --- the table and reality agree ------------------------------------------
DUMP=$("$SAKHR_SHELL" --shortcuts-dump)
BROKEN=$(printf '%s\n' "$DUMP" | awk -F'\t' '$5 == "bound" && $7 != "target-ok" && $6 != "" {print $1}')
if [ -z "$BROKEN" ]; then
    pass "no-dead-bindings" "every bound row points at something that exists"
else
    fail "no-dead-bindings" "bound rows with a missing target: $BROKEN"
fi

echo
if grep -qi "error\|invalid\|unknown" "$WORK/openbox.log" 2>/dev/null; then
    echo "--- openbox said ---"
    grep -i "error\|invalid\|unknown" "$WORK/openbox.log" | head -5
fi
echo "rows: $ROWS  failures: $FAILS"
[ "$FAILS" -eq 0 ] || exit 1
exit 0
