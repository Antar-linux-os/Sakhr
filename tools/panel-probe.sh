#!/bin/sh
# The panel on a real X session: one task button per open window that raises and
# minimises, the tray marks reading the machine, the clock opening a calendar,
# and the start menu's search launching what it found first.
#
#   tools/panel-probe.sh
#   SAKHR_SHELL=build/src/sakhr-shell tools/panel-probe.sh
set -u

SAKHR_SHELL="${SAKHR_SHELL:-sakhr-shell}"
SAKHR_SETTINGS="${SAKHR_SETTINGS:-sakhr-settings}"
DISPLAY_NUM="${SAKHR_PROBE_DISPLAY:-:96}"
WORK="${TMPDIR:-/tmp}/sakhr-panel-$$"
FAILS=0
SCREEN_H=768
PANEL_Y=$((768 - 46 + 23))
CLOCK_X=70
NET_X=$((118 + 10 + 7))    # the network mark, the right-hand one of the two
VOL_X=$((118 + 10 + 15 + 13 + 7))  # the volume mark, 15 wide and 13 apart

case "$SAKHR_SHELL" in
    */*)
        BIN_DIR="$(cd "$(dirname "$SAKHR_SHELL")" && pwd)"
        # The shell and the apps that sit beside it in a build tree: the network
        # mark opens the Settings app, and it has to be findable by name.
        PATH="$BIN_DIR:$BIN_DIR/apps/settings:$BIN_DIR/apps/filemanager:$PATH"
        export PATH
        ;;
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
# Every failure carries the bar's whole answer, not only the field that was
# wrong: a red run has to say what the shell was showing at that moment.
fail() {
    echo "FAIL  $1  $2"
    echo "state: $(state)"
    FAILS=$((FAILS + 1))
}
skip() { echo "SKIP  $1  $2"; }
state() { "$SAKHR_SHELL" --state 2>/dev/null || echo "menu=0 quick=0 calendar=0 tasks=0 active=-1"; }
field() { echo "$1" | tr ' ' '\n' | grep "^$2=" | cut -d= -f2; }
click() { timeout 5 xdotool mousemove "$1" "$2" click 1 2>/dev/null; sleep 1; }

Xvfb "$DISPLAY_NUM" -screen 0 1024x${SCREEN_H}x24 >"$WORK/xvfb.log" 2>&1 &
sleep 2
export DISPLAY="$DISPLAY_NUM"

mkdir -p "$HOME/.config/openbox"
cp "$(dirname "$0")/../data/openbox/rc.xml" "$HOME/.config/openbox/rc.xml"
openbox >"$WORK/openbox.log" 2>&1 &
sleep 2

# The first pinned button comes from the settings store, the same key the
# Settings app writes. A throwaway home holds it, so the panel is started with
# that key already set and a marker script behind it.
PROBE_HOME="$WORK/home"
mkdir -p "$PROBE_HOME/.config/sakhr"
printf '#!/bin/sh\ntouch %s/pinned-ran\n' "$WORK" > "$WORK/marker.sh"
chmod +x "$WORK/marker.sh"
# The mark the pinned button wears comes from the program's own .desktop entry
# and the icon theme, so both are written here the way an install would: an
# entry naming an icon, and a scalable file for the theme to hand back.
mkdir -p "$PROBE_HOME/.local/share/applications" \
         "$PROBE_HOME/.local/share/icons/hicolor/scalable/apps"
printf '[Desktop Entry]\nType=Application\nName=Sakhr probe mark\nExec=%s/marker.sh\nIcon=sakhr-panel-test\n' \
    "$WORK" > "$PROBE_HOME/.local/share/applications/sakhr-panel-test.desktop"
# The file manager's own entry and icon, the ones the tree ships, installed the
# way an install puts them: this is the two applications meeting on an icon, so
# the probe uses the real entry rather than a copy of its shape.
DATA_DIR="$(dirname "$0")/../data"
if [ -f "$DATA_DIR/sakhr-filemanager.desktop" ]; then
    cp "$DATA_DIR/sakhr-filemanager.desktop" "$PROBE_HOME/.local/share/applications/"
    mkdir -p "$PROBE_HOME/.local/share/icons"
    cp -r "$DATA_DIR/icons/hicolor" "$PROBE_HOME/.local/share/icons/" 2>/dev/null || true
fi
# The recent files row reads the machine's own recently-used list. Two bookmarks:
# one file that is there, one that is gone. Only the one that exists may be
# offered, and the row only exists when something is in it.
mkdir -p "$WORK/bin"
printf '#!/bin/sh\nprintf "%%s\\n" "$@" >> %s/opened.txt\n' "$WORK" > "$WORK/bin/xdg-open"
chmod +x "$WORK/bin/xdg-open"
PATH="$WORK/bin:$PATH"
export PATH
printf 'note\n' > "$WORK/ملف حديث.txt"
mkdir -p "$PROBE_HOME/.local/share"
cat > "$PROBE_HOME/.local/share/recently-used.xbel" <<XBEL
<?xml version="1.0" encoding="UTF-8"?>
<xbel version="1.0" xmlns:bookmark="http://www.freedesktop.org/standards/desktop-bookmarks" xmlns:mime="http://www.freedesktop.org/standards/shared-mime-info">
  <bookmark href="file://$WORK/%D9%85%D9%84%D9%81%20%D8%AD%D8%AF%D9%8A%D8%AB.txt" added="2026-12-11T10:00:00Z" modified="2026-12-11T10:00:00Z" visited="2026-12-11T10:05:00Z">
    <info><metadata owner="http://freedesktop.org"><mime:mime-type type="text/plain"/></metadata></info>
  </bookmark>
  <bookmark href="file://$WORK/gone.txt" added="2026-12-11T09:00:00Z" modified="2026-12-11T09:00:00Z" visited="2026-12-11T09:30:00Z"/>
</xbel>
XBEL
printf '%s\n' '<svg xmlns="http://www.w3.org/2000/svg" width="22" height="22">' \
    '  <rect width="22" height="22" fill="#b4b9bf"/>' '</svg>' \
    > "$PROBE_HOME/.local/share/icons/hicolor/scalable/apps/sakhr-panel-test.svg"
# The second pinned button is the file manager, pinned by the command its own
# entry runs, from the first frame: the two applications meet here, and the check
# has to see what the bar was built with, not what a rewrite mid-run reached.
printf '[panel]\npinned0=%s/marker.sh\npinned1=sakhr-filemanager\n' "$WORK" \
    > "$PROBE_HOME/.config/sakhr/settings.conf"

HOME="$PROBE_HOME" XDG_CONFIG_HOME="$PROBE_HOME/.config" "$SAKHR_SHELL" >"$WORK/shell.log" 2>&1 &
SHELL_PID=$!
sleep 3

if ! kill -0 "$SHELL_PID" 2>/dev/null; then
    echo "the shell did not stay up:"; cat "$WORK/shell.log"; exit 1
fi

# 2. The pinned keys cross from the store into the panel, and back out again.
# Done before any other window is opened: a settings window or a popup on top of
# the bar would swallow the click and the check would blame the panel.
S=$(state)
# The bar answers over a socket. If the answer arrived without the pinned fields
# at all, ask once more before calling it a failure: an answer cut short is the
# transport, not the panel. A second answer that is still missing them fails.
if ! echo "$S" | tr ' ' '\n' | grep -q '^pinned='; then
    sleep 1
    S=$(state)
fi
if [ "$(field "$S" pinned)" = "2" ]; then
    pass "pinned-from-store" "the store's two keys gave the bar two buttons"
else
    fail "pinned-from-store" "the store had two pinned commands, the bar reports pinned=$(field "$S" pinned)"
    # A red run has to say what the bar actually answered, not just what was
    # missing from it.
    echo "state: $S"
fi
# The button's mark: the entry's Icon=, resolved to the scalable file the theme
# has. A neutral mark here would mean the resolver never found the entry, which
# is the difference between a button that wears its program's mark and one that
# wears a placeholder nobody can name.
# The button reads the Icon= of its program's entry. Whether that name resolves
# to a file depends on what this machine can decode, so the check here is the
# name the entry gave; the file it resolves to is checked with the file manager's
# real entry below, which ships both an SVG and PNGs.
PIN_ICON=$(field "$S" pinned-icons | cut -d'|' -f1)
case "$PIN_ICON" in
    sakhr-panel-test|sakhr-panel-test@*)
        pass "pinned-icon" "the pinned button reads its entry's own Icon= ($PIN_ICON)";;
    *)
        fail "pinned-icon" "the pinned button resolved to '$PIN_ICON', expected its entry's Icon= name";;
esac

# The recent row: one bookmark exists, one points at a file that is gone.
if [ "$(field "$S" recent)" = "1" ]; then
    pass "recent-files" "the recent row offers the one file that still exists, not the one that is gone"
else
    fail "recent-files" "the bar reports recent=$(field "$S" recent), expected 1: one of the two bookmarks is a file that is gone"
fi

# The row is a promise: a file listed and not opened is the same lie as a button
# that does nothing, so the click is part of the check. The menu reports where it
# drew its own row and the first file, and the file name has a space and Arabic
# letters in it, so a bookmark URI that was not decoded looks missing here.
"$SAKHR_SHELL" --toggle-menu 2>/dev/null
sleep 1
S=$(state)
ROW=$(field "$S" recent-row)
if [ -z "$ROW" ]; then
    fail "recent-click" "the menu did not say where its recent row is ($S)"
else
    ROW_X=$(echo "$ROW" | cut -d, -f1); ROW_Y=$(echo "$ROW" | cut -d, -f2)
    ROW_W=$(echo "$ROW" | cut -d, -f3); ROW_H=$(echo "$ROW" | cut -d, -f4)
    click $(( ROW_X + ROW_W / 2 )) $(( ROW_Y + ROW_H / 2 ))
    sleep 1
    S=$(state)
    FIRST=$(field "$S" recent-first)
    if [ -z "$FIRST" ]; then
        fail "recent-click" "clicking the row put no files on screen ($S)"
    else
        click "$(echo "$FIRST" | cut -d, -f1)" "$(echo "$FIRST" | cut -d, -f2)"
        sleep 2
        if [ -s "$WORK/opened.txt" ] && grep -q 'ملف حديث' "$WORK/opened.txt"; then
            pass "recent-click" "clicking the file opened it with the machine's own handler"
        else
            fail "recent-click" "the file row was clicked and nothing opened (opened.txt: $(cat "$WORK/opened.txt" 2>/dev/null))"
        fi
    fi
fi
# Picking a file closes the menu. If it is still open, close it before the next
# click: a click meant for the bar would land on the menu instead.
if [ "$(field "$(state)" menu)" = "1" ]; then
    "$SAKHR_SHELL" --toggle-menu 2>/dev/null
    sleep 1
fi


# The second button is the file manager. Its mark has to be that entry's own
# file, whichever extension the theme gives back: a machine without the SVG
# plugin resolves the PNG, and that is the right answer, not a failure.
FM_ICON=$(field "$(state)" pinned-icons | cut -d'|' -f2)
case "$FM_ICON" in
    sakhr-filemanager@*"/icons/"*"/apps/sakhr-filemanager."*)
        pass "filemanager-icon" "the file manager's button wears its own entry's mark ($FM_ICON)";;
    *)
        fail "filemanager-icon" "the file manager's button resolved to '$FM_ICON', expected its entry's own file";;
esac

# And the key can be cleared while the shell runs: that path is checked below for
# the first button, so this one is cleared here to leave one button to click.
printf '[panel]\npinned0=%s/marker.sh\npinned1=\n' "$WORK" \
    > "$PROBE_HOME/.config/sakhr/settings.conf"
sleep 3

# The panel says where its pinned buttons are and what the store told it, so the
# click lands on the button rather than on the probe's arithmetic.
PIN_RECT=$(field "$(state)" pinned-rects | cut -d';' -f1)
PIN_CMD=$(field "$(state)" pinned-cmd | cut -d'|' -f1)
PIN_X=$(( ${PIN_RECT%%,*} + ${PIN_RECT##*,} / 2 ))
PIN_Y=$(( $(echo "$PIN_RECT" | cut -d, -f2) + 17 ))
echo "pinned: rect=$PIN_RECT command=$PIN_CMD"
click "$PIN_X" "$PIN_Y"
RAN=0
for _ in 1 2 3 4 5; do
    if [ -f "$WORK/pinned-ran" ]; then RAN=1; break; fi
    sleep 1
done
if [ "$RAN" = "1" ]; then
    pass "pinned-launches" "clicking the first pinned button ran the command from the store"
else
    fail "pinned-launches" "the pinned button did not run the command in panel/pinned0"
    tail -5 "$WORK/shell.log" 2>/dev/null
fi
# The key is written by the Settings app when it can: that is the boundary the
# value actually crosses. Without that flag yet, the same file is written by
# hand so the panel's half is still checked.
set_pinned() {
    if "$SAKHR_SETTINGS" --help 2>&1 | grep -q -- "--set-pinned"; then
        "$SAKHR_SETTINGS" --home "$PROBE_HOME" --set-pinned "$1" >/dev/null 2>&1
    else
        printf '[panel]\npinned0=%s\npinned1=\n' "${1#0=}" > "$PROBE_HOME/.config/sakhr/settings.conf"
    fi
}

# Clearing the key while the shell runs must take the button away.
set_pinned "0="
sleep 4
if [ "$(field "$(state)" pinned)" = "0" ]; then
    pass "pinned-cleared" "an emptied key took the button away, no fallback put it back"
else
    fail "pinned-cleared" "the key was emptied and the bar still reports pinned=$(field "$(state)" pinned)"
fi

# And a second command set while the shell runs reaches the live button, so the
# path is proved after startup too, not only at start.
printf '#!/bin/sh\ntouch %s/pinned-ran-2\n' "$WORK" > "$WORK/marker2.sh"
chmod +x "$WORK/marker2.sh"
set_pinned "0=$WORK/marker2.sh"
sleep 4
if [ "$(field "$(state)" pinned)" = "1" ]; then
    pass "pinned-set-live" "a command set while the shell ran brought the button back"
else
    fail "pinned-set-live" "the key was set and the bar reports pinned=$(field "$(state)" pinned)"
fi
click "$PIN_X" "$PIN_Y"
RAN2=0
for _ in 1 2 3 4 5; do
    if [ -f "$WORK/pinned-ran-2" ]; then RAN2=1; break; fi
    sleep 1
done
if [ "$RAN2" = "1" ]; then
    pass "pinned-launches-live" "the live button ran the second command"
else
    fail "pinned-launches-live" "the live button did not run the second command"
    tail -5 "$WORK/shell.log" 2>/dev/null
fi


BEFORE=$(field "$(state)" tasks)
xterm -title 'الطرفية — صخر' -geometry 40x10+40+40 -e sleep 600 >/dev/null 2>&1 &
sleep 2
xterm -title 'ثانية' -geometry 40x10+400+40 -e sleep 600 >/dev/null 2>&1 &
sleep 3

# What the bar read from the two windows: a button labelled with a generic word
# is a title that was never read, and the log has to say which of the two it was.
"$SAKHR_SHELL" --windows-dump 2>/dev/null | sed 's/^/window: /' || true
# The button says what is open, so it carries the window's own title.
DUMP=$("$SAKHR_SHELL" --windows-dump 2>/dev/null)
if echo "$DUMP" | grep -q 'الطرفية — صخر' && echo "$DUMP" | grep -q 'ثانية'; then
    pass "task-titles" "both buttons carry the windows' own titles"
else
    fail "task-titles" "the bar did not read the Arabic window titles ($DUMP)"
fi

# 1. Each window the shell did not open gets its own button.
S=$(state)
TASKS=$(field "$S" tasks)
if [ "${TASKS:-0}" -gt "${BEFORE:-0}" ]; then
    pass "tasks" "two windows opened, the bar went from ${BEFORE:-0} to $TASKS buttons ($S)"
else
    fail "tasks" "the bar shows $TASKS buttons, it showed ${BEFORE:-0} before the windows opened ($S)"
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
BEFORE=$(field "$(state)" active)
click "$X" "$PANEL_Y"
AFTER=$(field "$(state)" active)
if [ "$AFTER" = "0" ] && [ "$AFTER" != "$BEFORE" ]; then
    pass "click-raises" "clicking the first button made window 0 active (was $BEFORE)"
elif [ "$AFTER" = "0" ]; then
    pass "click-raises" "window 0 is active after the click"
else
    fail "click-raises" "the click did not change the active window ($BEFORE -> $AFTER)"
fi

# 4. A second click minimises it: the bar stops calling it the active window.
click "$X" "$PANEL_Y"
AFTER2=$(field "$(state)" active)
if [ "$AFTER2" != "0" ]; then
    pass "click-minimises" "the second click put it away (active moved to $AFTER2)"
else
    fail "click-minimises" "the second click left it active"
fi

# 5. The tray reads the machine, and says so.
S=$(state)
NET=$(field "$S" net)
VOL=$(field "$S" vol)
if [ -n "$NET" ] && [ -n "$VOL" ]; then
    pass "tray-state" "network=$NET bars=$(field "$S" bars) volume=$VOL muted=$(field "$S" mute)"
else
    fail "tray-state" "the tray reports no state ($S)"
fi

# 6. Clicking a tray mark opens the quick settings, and the same click closes them.
# The network mark is the one at the right of the two: it opens the Settings
# app's own network page instead.
S=$(state)
if [ -n "$(field "$S" pinned)" ]; then
    pass "pinned-counted" "the bar reports pinned=$(field "$S" pinned) buttons"
else
    fail "pinned-counted" "the bar does not report its pinned buttons"
fi

click "$NET_X" "$PANEL_Y"
SETTINGS_UP=0
for _ in 1 2 3 4 5 6; do
    if xdotool search --class sakhr-settings >/dev/null 2>&1; then
        SETTINGS_UP=1
        break
    fi
    sleep 1
done
if [ "$SETTINGS_UP" = "1" ]; then
    pass "network-opens-settings" "the network mark opened the Settings app"
    pkill -f "sakhr-settings" 2>/dev/null
    sleep 1
else
    fail "network-opens-settings" "the network mark did not open the Settings app"
fi

click "$VOL_X" "$PANEL_Y"
QUICK=$(field "$(state)" quick)
if [ "$QUICK" = "1" ]; then
    pass "tray-opens-quick" "the tray click opened the quick settings"
else
    fail "tray-opens-quick" "the tray click left quick=$QUICK"
fi
click "$VOL_X" "$PANEL_Y"
QUICK=$(field "$(state)" quick)
if [ "$QUICK" = "0" ]; then
    pass "tray-closes-quick" "the second click closed them"
else
    fail "tray-closes-quick" "the quick settings stayed open (quick=$QUICK)"
fi

# 7. The clock opens the calendar, today's month, and closes again.
click "$CLOCK_X" "$PANEL_Y"
S=$(state)
CAL=$(field "$S" calendar)
MONTH=$(field "$S" month)
EXPECTED=$(date +%Y-%m)
TODAY=$(date +%Y-%m-%d)
if [ "$CAL" = "1" ] && [ "$MONTH" = "$EXPECTED" ]; then
    pass "clock-calendar" "the clock opened the calendar on $MONTH"
else
    fail "clock-calendar" "expected the calendar on $EXPECTED, the shell reports calendar=$CAL month=$MONTH"
fi
if [ "$(field "$S" day)" = "$TODAY" ]; then
    pass "calendar-today" "the calendar starts on today, $TODAY"
else
    fail "calendar-today" "the calendar starts on $(field "$S" day), expected $TODAY"
fi
# The Hijri month the calendar's own header line names has to be the Hijri month
# of the day it has selected, the same answer --hijri gives for that day. It is
# not enough that a Hijri line exists: naming a month the footer contradicts is
# how the two got out of step once already.
DAY=$(field "$S" day)
CAL_HIJRI=$("$SAKHR_SHELL" --hijri "$DAY" 2>/dev/null | awk '{print $2}')
CAL_MONTH=$(field "$S" hijri-month)
CAL_YEAR=$(field "$S" hijri-year)
if [ -n "$CAL_HIJRI" ] && [ "$CAL_MONTH" = "$(echo "$CAL_HIJRI" | cut -d- -f2)" ] \
   && [ "$CAL_YEAR" = "$(echo "$CAL_HIJRI" | cut -d- -f1)" ]; then
    pass "calendar-hijri" "the header's Hijri month is the selected day's, $CAL_HIJRI"
else
    fail "calendar-hijri" "for $DAY --hijri says $CAL_HIJRI, the calendar's line says $CAL_YEAR-$CAL_MONTH"
fi
click "$CLOCK_X" "$PANEL_Y"
if [ "$(field "$(state)" calendar)" = "0" ]; then
    pass "calendar-closes" "the second click closed the calendar"
else
    fail "calendar-closes" "the calendar stayed open"
fi

# 8. The search finds, filters, and Enter starts the first result.
"$SAKHR_SHELL" --apps-dump >"$WORK/apps.tsv" 2>/dev/null
TOTAL=$(wc -l <"$WORK/apps.tsv" | tr -d ' ')
# Prefer a terminal, then any entry whose name is plain ASCII, so xdotool can
# type its first letters on a Latin keyboard.
ENTRY=$(awk -F'\t' 'tolower($2) ~ /xterm/ { print; exit }' "$WORK/apps.tsv")
[ -n "$ENTRY" ] || ENTRY=$(awk -F'\t' 'length($2) > 3 && $2 ~ /^[ -~]+$/ { print; exit }' "$WORK/apps.tsv")
if [ -z "$ENTRY" ] || [ "${TOTAL:-0}" -lt 2 ]; then
    skip "search" "the machine lists no ASCII-named application to search for ($TOTAL entries)"
else
    NAME=$(echo "$ENTRY" | cut -f2)
    EXEC=$(echo "$ENTRY" | cut -f3 | awk '{ print $1 }')
    BASE=$(basename "$EXEC")
    QUERY=$(echo "$NAME" | cut -c1-3)

    "$SAKHR_SHELL" --toggle-menu >/dev/null 2>&1
    sleep 1
    timeout 5 xdotool type --delay 80 "$QUERY" 2>/dev/null
    sleep 1
    FOUND=$(field "$(state)" results)
    if [ "${FOUND:-0}" -ge 1 ]; then
        pass "search-finds" "\"$QUERY\" found $FOUND of $TOTAL applications"
    else
        fail "search-finds" "\"$QUERY\" found nothing of $TOTAL applications"
    fi

    timeout 5 xdotool key --clearmodifiers ctrl+a 2>/dev/null
    timeout 5 xdotool type --delay 80 "zzqqxx" 2>/dev/null
    sleep 1
    NONE=$(field "$(state)" results)
    if [ "${NONE:-1}" = "0" ]; then
        pass "search-filters" "a query that matches nothing shows nothing"
    else
        fail "search-filters" "a query that matches nothing still shows $NONE rows"
    fi

    timeout 5 xdotool key --clearmodifiers ctrl+a 2>/dev/null
    timeout 5 xdotool type --delay 80 "$QUERY" 2>/dev/null
    sleep 1
    # A launched program may be a wrapper script that execs something else, so
    # the proof is a new window in the bar, not a process name.
    BEFORE_WINDOWS=$(field "$(state)" tasks)
    timeout 5 xdotool key Return 2>/dev/null
    sleep 4
    AFTER_WINDOWS=$(field "$(state)" tasks)
    if [ "${AFTER_WINDOWS:-0}" -gt "${BEFORE_WINDOWS:-0}" ]; then
        pass "search-launch" "Enter started $BASE and it opened a window ($BEFORE_WINDOWS -> $AFTER_WINDOWS)"
    else
        fail "search-launch" "Enter did not start $NAME ($BEFORE_WINDOWS -> $AFTER_WINDOWS windows)"
    fi
    "$SAKHR_SHELL" --toggle-menu >/dev/null 2>&1
fi

# 8b. The sound line tells the truth about the mixer that is here.
if [ -n "$(field "$(state)" mixer)" ]; then
    pass "mixer-state" "the shell reports mixer=$(field "$(state)" mixer) and volume=$(field "$(state)" vol)"
else
    fail "mixer-state" "the shell does not say whether there is a mixer"
fi

# 9. A failure says so on the screen, not only in the log.
"$SAKHR_SHELL" --notice "اختبار|جملة تجريبية" >/dev/null 2>&1
sleep 1
if [ "$(field "$(state)" notice)" = "1" ]; then
    pass "notice-shows" "the shell put the message on the screen"
else
    fail "notice-shows" "the shell did not show the message"
fi
sleep 8
if [ "$(field "$(state)" notice)" = "0" ]; then
    pass "notice-dismisses" "the message went away by itself"
else
    fail "notice-dismisses" "the message stayed on the screen"
fi

# 9b. A session action asks first, and this machine's own command is what it
# would run. The command is printed, not executed: a CI runner that powers itself
# off is not a test, it is an outage.
DRY=$("$SAKHR_SHELL" --session-dry-run poweroff 2>&1)
case "$DRY" in
    *poweroff*|*loginctl*|*systemctl*)
        pass "session-command" "shut down maps to this machine's own command ($DRY)";;
    *)
        fail "session-command" "shut down printed '$DRY'";;
esac
"$SAKHR_SHELL" --command win-l 2>/dev/null
sleep 1
if [ "$(field "$(state)" confirm)" = "1" ]; then
    pass "session-confirms" "the lock shortcut asks before it acts"
else
    fail "session-confirms" "the lock shortcut did not ask (confirm=$(field "$(state)" confirm))"
fi
timeout 5 xdotool key Escape 2>/dev/null
CONFIRM_AFTER=1
for _ in 1 2 3 4 5; do
    sleep 1
    CONFIRM_AFTER=$(field "$(state)" confirm)
    [ "$CONFIRM_AFTER" = "0" ] && break
    timeout 5 xdotool key Escape 2>/dev/null
done
if [ "$CONFIRM_AFTER" = "0" ]; then
    pass "session-cancels" "Escape answered no, and nothing ran"
else
    fail "session-cancels" "the question stayed on the screen after Escape"
fi

# 10. The bar counts what it could not show instead of dropping it.
S=$(state)
TASKS=$(field "$S" tasks)
SHOWN=$(field "$S" shown)
if [ "${SHOWN:-0}" -ge 1 ] && [ "${SHOWN:-0}" -le "${TASKS:-0}" ]; then
    pass "overflow-counted" "$TASKS windows, $SHOWN buttons on the bar"
else
    fail "overflow-counted" "the bar reports tasks=$TASKS shown=$SHOWN"
fi

# 11. Win+1..9 runs what is pinned in that slot, and a right-click on a task
# button can pin the program the window named. Both are the same two keys and
# the same launcher the Settings app writes to.
printf '#!/bin/sh\ntouch %s/pinned-ran-3\n' "$WORK" > "$WORK/marker3.sh"
chmod +x "$WORK/marker3.sh"
set_pinned "0=$WORK/marker3.sh"
sleep 4
"$SAKHR_SHELL" --command win-1 2>/dev/null
sleep 3
if [ -f "$WORK/pinned-ran-3" ]; then
    pass "win-1" "Win+1 ran the command pinned in the first slot"
else
    fail "win-1" "Win+1 did not run the first pinned command"
fi

S=$(state)
TASK_RECT=$(field "$S" rects | cut -d';' -f1)
if [ -n "$TASK_RECT" ]; then
    TX=$(( ${TASK_RECT%%,*} + ${TASK_RECT##*,} / 2 ))
    TY=$(( $(echo "$TASK_RECT" | cut -d, -f2) + 17 ))
    # The menu is opened with the right button and answered from the keyboard:
    # تكبير، تصغير، إغلاق، تثبيت — the fourth entry is the pin. A popup takes the
    # keyboard when it opens, so Down and Return reach it the way a person's do.
    timeout 5 xdotool mousemove "$TX" "$TY" click 3 2>/dev/null
    sleep 1
    MENU=$(timeout 5 xdotool search --onlyvisible --class sakhr-shell 2>/dev/null | tail -1)
    [ -n "$MENU" ] && timeout 5 xdotool windowactivate --sync "$MENU" 2>/dev/null
    timeout 5 xdotool key --clearmodifiers Down Down Down Down Return 2>/dev/null
    for _ in 1 2 3 4 5 6; do
        sleep 1
        S=$(state)
        [ "$(field "$S" pinned)" = "2" ] && break
    done
    PINNED_CMD2=$(field "$S" pinned-cmd | cut -d'|' -f2)
    if [ "$(field "$S" pinned)" = "2" ] && [ -n "$PINNED_CMD2" ] && [ "$PINNED_CMD2" != "-" ]; then
        pass "task-pin" "right-clicking a task button and picking تثبيت pinned its program ($PINNED_CMD2)"
    else
        fail "task-pin" "right-clicking a task button did not pin it (pinned=$(field "$S" pinned) cmd=$(field "$S" pinned-cmd))"
    fi
else
    fail "task-pin" "the bar reported no task buttons to right-click"
fi

echo
echo "failures: $FAILS"
[ "$FAILS" -eq 0 ] || exit 1
exit 0
