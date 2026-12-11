#!/bin/sh
# The two numbers the maturity table asks for, measured on the machine that runs
# it: the shell's resident memory and how long its first frame takes.
#
#   tools/measure.sh                 # uses sakhr-shell from PATH
#   SAKHR_SHELL=build/src/sakhr-shell tools/measure.sh
#
# Prints shell_rss_mb= and first_paint_ms= and exits 0. No display is needed.
set -eu

SAKHR_SHELL="${SAKHR_SHELL:-sakhr-shell}"
TMP="${TMPDIR:-/tmp}/sakhr-measure-$$"
mkdir -p "$TMP"
trap 'rm -rf "$TMP"' EXIT

if ! command -v "$SAKHR_SHELL" >/dev/null 2>&1 && [ ! -x "$SAKHR_SHELL" ]; then
    echo "measure: $SAKHR_SHELL is not on PATH" >&2
    exit 1
fi

# Milliseconds from /proc/uptime: centisecond resolution, and the one clock that
# exists on glibc and musl alike. busybox date has no %N, which is why the musl
# job measured 0 ms with date.
now_ms() {
    awk '{ printf "%d", $1 * 100 }' /proc/uptime
}

# First paint: the time from launch to a written 1024x768 frame.
start=$(now_ms)
SAKHR_OFFSCREEN=1 "$SAKHR_SHELL" --screenshot "$TMP/frame.png" --size 1024x768 >/dev/null 2>&1
end=$(now_ms)
first_paint_ms=$(( end - start ))

if [ ! -s "$TMP/frame.png" ]; then
    echo "measure: no frame was written" >&2
    exit 1
fi

# Resident memory of the running shell, after it has settled.
SAKHR_OFFSCREEN=1 "$SAKHR_SHELL" >/dev/null 2>&1 &
pid=$!
sleep 2
rss_kb=$(awk '/^VmRSS:/ {print $2}' "/proc/$pid/status" 2>/dev/null || echo 0)
kill "$pid" 2>/dev/null || true
wait "$pid" 2>/dev/null || true

# One decimal place, integer arithmetic only: busybox awk has no printf %f width
# trouble, but sh has no floating point.
shell_rss_mb=$(( rss_kb / 1024 ))

echo "shell_rss_mb=$shell_rss_mb"
echo "first_paint_ms=$first_paint_ms"
exit 0
