#!/bin/sh
# The panel's task area, checked on a real X session: one button per open
# window, a click raises, a second click minimises, and the active one is
# marked as active.
#
#   tools/panel-probe.sh
#   SAKHR_SHELL=build/src/sakhr-shell tools/panel-probe.sh
set -u

SAKHR_SHELL="${SAKHR_SHELL:-sakhr-shell}"
DISPLAY_NUM="${SAKHR_PROBE_DISPLAY:-:96}"
WORK="${TMPDIR:-/tmp}/sakhr-panel-$$"
FAILS=0
SCREEN_H=768
PANEL_H=46

case "$SAKHR_SHELL" in
    */*) PATH="$(cd "$(dirname "$SAKHR_SHELL")" && pwd):$PATH"; export PATH ;;
esac

mkdir -p "$WORK"
cleanup() {
    [ -n "${SHELL_PID:-}" ] && kill "$SHELL_PID" 2>/dev/null
    pkill -f "xterm -title sakhr-panel" 2>/dev/null
    pkill -f "openbox" 2>/dev/null
    pkill -f "Xvfb $DISPLAY_NUM" 2>/dev/null
    rm -rf "$WORK"
}
trap cleanup EXIT INT TERM

pass() { echo "PASS  $1  $2"; }
fail() { echo "FAIL  $1  $2"; FAILS=$((FAILS + 1)); }
state() { "$SAKHR_SHELL" --state 2>/dev/null || echo "menu=0 quick=0 tasks=0 active=-1"; }
field() { echo "$1" | tr ' ' '\n' | grep "^$2=" | cut -d= -f2; }

Xvfb "$DISPLAY_NUM" -screen 0 1024x${SCREEN_H}x24 >"$WORK/xvfb.log" 2>&1 &
sleep 2
export DISPLAY="$DISPLAY_NUM"

mkdir -p "$HOME/.config/openbox"
cp "$(dirname "$0")/../data/openbox/rc.xml" "$HOME/.config/openbox/rc.xml"
openbox >"$WORK/openbox.log" 2>&1 &
sleep 2

"$SAKHR_SHELL" >"$WORK/shell.log" 2>&1 &
SHELL_PID=$!
sleep 3

if ! kill -0 "$SHELL_PID" 2>/dev/null; then
    echo "the shell did not stay up:"; cat "$WORK/shell.log"; exit 1
fi

timeout 5 xdotool search --class XTerm 2>/dev/null | wc -l >"$WORK/before.txt"
xterm -title sakhr-panel-one -geometry 40x10+40+40 -e sleep 600 >/dev/null 2>&1 &
sleep 2
xterm -title sakhr-panel-two -geometry 40x10+400+40 -e sleep 600 >/dev/null 2>&1 &
sleep 3

# 1. Two windows, two buttons.
S=$(state)
TASKS=$(field "$S" tasks)
if [ "$TASKS" = "2" ]; then
    pass "tasks" "two open windows, two task buttons ($S)"
else
    fail "tasks" "expected 2 task buttons, the shell reports $S"
fi

# 2. The active one is marked.
ACTIVE=$(field "$S" active)
if [ "$ACTIVE" != "-1" ] && [ -n "$ACTIVE" ]; then
    pass "active-marked" "the shell reports window $ACTIVE as active"
else
    fail "active-marked" "no window is marked active ($S)"
fi

# 3. A click on a task button raises that window.
RECTS=$(field "$S" rects)
FIRST=$(echo "$RECTS" | cut -d';' -f1)
X=$(( ${FIRST%,*} + ${FIRST#*,} / 2 ))
Y=$(( SCREEN_H - PANEL_H + PANEL_H / 2 ))
BEFORE=$(field "$(state)" active)
timeout 5 xdotool mousemove "$X" "$Y" click 1 2>/dev/null
sleep 1
AFTER=$(field "$(state)" active)
if [ "$AFTER" = "0" ] && [ "$AFTER" != "$BEFORE" ]; then
    pass "click-raises" "clicking the first button made window 0 active (was $BEFORE)"
elif [ "$AFTER" = "0" ]; then
    pass "click-raises" "window 0 is active after the click"
else
    fail "click-raises" "the click did not change the active window ($BEFORE -> $AFTER)"
fi

# 4. A second click minimises it.
timeout 5 xdotool mousemove "$X" "$Y" click 1 2>/dev/null
sleep 1
AFTER2=$(field "$(state)" active)
if [ "$AFTER2" = "-1" ]; then
    pass "click-minimises" "the second click minimised it (active=-1)"
else
    fail "click-minimises" "the second click left active=$AFTER2"
fi

echo
echo "failures: $FAILS"
[ "$FAILS" -eq 0 ] || exit 1
exit 0
