#!/bin/sh
# What the shell costs on its own: idle CPU over a real window with nothing
# happening, and PSS, in weak-device mode with no compositor and with one
# running, so the difference between the two is measured instead of argued.
#
#   SAKHR_SHELL=build/src/sakhr-shell tools/measure-shell.sh
#
# Prints shell_<case>_idle_cpu_pct=, shell_<case>_pss_mb= and
# shell_<case>_rss_mb= for weak_nocompositor and weak_composited, then
# shell_measure_ok and exits 0.
set -eu

SAKHR_SHELL="${SAKHR_SHELL:-sakhr-shell}"
D=":${SAKHR_MEASURE_DISPLAY_NUM:-93}"
WORK="${TMPDIR:-/tmp}/sakhr-measure-$$"
SHELL_PID=""; XVFB_PID=""; OB_PID=""; PICOM_PID=""

cleanup() {
    [ -n "$PICOM_PID" ] && kill "$PICOM_PID" 2>/dev/null || true
    [ -n "$SHELL_PID" ] && kill "$SHELL_PID" 2>/dev/null || true
    [ -n "$OB_PID" ] && kill "$OB_PID" 2>/dev/null || true
    [ -n "$XVFB_PID" ] && kill "$XVFB_PID" 2>/dev/null || true
    pkill -f "xterm -title sakhr-measure" 2>/dev/null || true
    rm -rf "$WORK"
}
trap cleanup EXIT INT TERM

# Weak-device mode on, in a throwaway home: this is the machine the numbers are
# for, not whatever the machine running the measurement has stored.
mkdir -p "$WORK/home/.config/sakhr"
printf '[appearance]\nweak_mode=true\n' > "$WORK/home/.config/sakhr/settings.conf"

export XDG_DATA_DIRS="${PWD}/data:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"

Xvfb "$D" -screen 0 1024x768x24 >"$WORK/xvfb.log" 2>&1 &
XVFB_PID=$!
sleep 3
export DISPLAY="$D"
openbox >"$WORK/openbox.log" 2>&1 &
OB_PID=$!
sleep 2
HOME="$WORK/home" "$SAKHR_SHELL" >"$WORK/shell.log" 2>&1 &
SHELL_PID=$!
sleep 4
# One real window with nothing happening in it: the bar has a task button and
# the shell is idle. That is the state the number is about.
xterm -title sakhr-measure -geometry 40x9+80+90 -e sleep 600 >"$WORK/xterm.log" 2>&1 &
sleep 5

ticks() { awk '{print $14 + $15}' "/proc/$1/stat"; }
pss_kb() { awk '/^Pss:/ {print $2}' "/proc/$1/smaps_rollup" 2>/dev/null || echo 0; }
rss_kb() { awk '/^VmRSS:/ {print $2}' "/proc/$1/status" 2>/dev/null || echo 0; }

# A 30 second window, not 10: one tick in ten seconds would read as a whole
# percent, and the answer here is a fraction of one.
WINDOW=30
measure() {
    label="$1"
    before=$(ticks "$SHELL_PID")
    sleep "$WINDOW"
    after=$(ticks "$SHELL_PID")
    hz=$(getconf CLK_TCK 2>/dev/null || echo 100)
    # The raw tick count rides along: a 0.00 that cannot be checked is a number
    # nobody should quote.
    echo "shell_${label}_ticks=$((after - before)) window_s=$WINDOW hz=$hz"
    cpu=$(awk -v d="$((after - before))" -v h="$hz" -v w="$WINDOW" 'BEGIN { printf "%.3f", (d / h) / w * 100 }')
    pss=$(pss_kb "$SHELL_PID")
    rss=$(rss_kb "$SHELL_PID")
    echo "shell_${label}_idle_cpu_pct=$cpu"
    echo "shell_${label}_pss_mb=$(awk -v k="$pss" 'BEGIN { printf "%.1f", k / 1024 }')"
    echo "shell_${label}_rss_mb=$(awk -v k="$rss" 'BEGIN { printf "%.1f", k / 1024 }')"
}

measure weak_nocompositor

if command -v picom >/dev/null 2>&1; then
    picom --backend xrender >"$WORK/picom.log" 2>&1 &
    PICOM_PID=$!
    sleep 5
    measure weak_composited
else
    echo "shell_weak_composited_idle_cpu_pct=skipped"
    echo "shell_weak_composited_pss_mb=skipped"
fi

if ! kill -0 "$SHELL_PID" 2>/dev/null; then
    echo "the shell did not stay up:" >&2
    cat "$WORK/shell.log" >&2
    exit 1
fi

echo "shell_measure_ok"
exit 0
