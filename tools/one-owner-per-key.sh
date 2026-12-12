#!/bin/sh
# One owner per Super key.
#
# On 12 December the shell grabbed the bare Windows key and openbox bound W-Left,
# W-Right, W-Up, W-Down and W-d. An X grab on a key stays active while that key is
# held, so every Super+<key> combination went to the shell, which deliberately does
# not handle the arrows: snapping and show-desktop did nothing, both were written
# down as working, and the probe that noticed had been red for four commits.
#
# Two programs owning one key is not a bug either program can see on its own. This
# reads both owners out of their own source - the window manager's keybinds from
# data/openbox/rc.xml and the shell's combo table from src/core/superkeygrab.cpp -
# and fails if a Super combination is in both.
#
#   tools/one-owner-per-key.sh
#
# Prints the two lists, then the verdict.
set -u

RCXML=data/openbox/rc.xml
GRAB=src/core/superkeygrab.cpp

[ -f "$RCXML" ] || { echo "no $RCXML"; exit 2; }
[ -f "$GRAB" ] || { echo "no $GRAB"; exit 2; }

# What the window manager binds under the Super modifier, as the key name after "W-".
wm=$(sed -n 's/.*<keybind key="W-\([^"]*\)".*/\1/p' "$RCXML" | tr 'A-Z' 'a-z' | sort -u)

# What the shell grabs: every keysym in the combo table, minus the XK_ prefix. One
# line can carry several entries, so the match is per occurrence and not per line.
sh_keys=$(grep -oE '\{XK_[A-Za-z0-9_]+' "$GRAB" | sed 's/^{XK_//' | tr 'A-Z' 'a-z' | sort -u)

echo "the window manager owns: $(printf '%s' "$wm" | tr '\n' ' ')"
echo "the shell owns:          $(printf '%s' "$sh_keys" | tr '\n' ' ')"

wmf=$(mktemp); shf=$(mktemp); trap 'rm -f "$wmf" "$shf"' EXIT
printf '%s\n' "$wm" | grep . | sort >"$wmf"
printf '%s\n' "$sh_keys" | grep . | sort >"$shf"
both=$(comm -12 "$wmf" "$shf")
if [ -n "$both" ]; then
	echo
	for k in $both; do
		echo "FAIL  W-$k is bound by the window manager and grabbed by the shell: the grab wins and the window manager's action never runs"
	done
	exit 1
fi

# What this compared, and what it did not. A check that only says "fine" cannot be
# told apart from a check that looked at nothing.
echo "not compared: bindings without the Super modifier (Alt+Tab, Alt+F4, Print), and any"
echo "              Super combination that neither program binds - the rows in"
echo "              docs/shortcuts.md are not read here yet"
echo 'one owner per Super key'
