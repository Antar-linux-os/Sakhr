#!/bin/sh
# Every setting the settings app writes must be read by something outside it.
#
# A switch that moves and changes nothing teaches a person that the system
# ignores them, which is worse than a switch that says it is not built. This is
# the pane-token rule pointed at the config: one writer, at least one reader, and
# a check that says so before anyone has to notice on a screenshot.
#
#   tools/every-key-has-a-reader.sh
#
# Prints one line per setting and exits non-zero if one has no reader.
set -eu

# The settings the shell keeps, as the accessor each one is read through.
#
# This list used to be the only list, and panelHeight was not on it: the panel and
# main.cpp both read it, and the check never looked, so it reported "every setting is
# read" while a setting went unexamined. A hand-kept list is a blind spot that reports
# itself as a clean result, so the store's own declarations are read below and any
# setting missing from here fails.
KEYS="effectsEnabled transparencyPercent weakMode weakModeNow arabicDigits hijriCalendar displayName pinnedCommand panelHeight"

# Written and not read yet, with the surface that will read it and the date it was
# last confirmed unread. An entry here must be removed as soon as its reader lands,
# and the check below fails if it is not: a list of exceptions that quietly stays
# correct is how this rots.
#
# On 12 December this list had hijriCalendar on it, and the panel had been reading
# it for a while (dateText() renders the Hijri date). The check was red on every
# commit for a defect that no longer existed, so nobody could see the compile error
# that landed behind it. An exception that is no longer needed is worse than none:
# it is a red light everyone learns to walk past.
KNOWN_UNREAD="displayName:the lock screen shows it, and there is no lock screen yet (still unread 2026-12-12)"

# A reader is a call on a settings object, not any line containing the word:
# libfm's own displayName() is not a reader of our display name, and a grep that
# cannot tell them apart is a check nobody can trust.
readers_of() {
    grep -rnE "(settings|store|m_settings|m_store|store_|settings_)\s*(->|\.)\s*$1\b" \
        --include='*.cpp' --include='*.h' src \
        | grep -v '^src/apps/settings/' \
        | grep -v '^src/core/settingsstore' \
        || true
}

unread=0
failed=0

# Every getter the store declares has to be on the list above. This is what the check
# looked at, said out loud: a setting the store adds and this file does not name would
# otherwise pass by being invisible.
declared=$(sed -n 's/^ *[A-Za-z][A-Za-z0-9_:<> ]* \([a-zA-Z]*\)() const;.*/\1/p' \
	src/core/settingsstore.h | sort -u)
for key in $declared; do
	if ! printf '%s\n' $KEYS | grep -qx "$key"; then
		echo "FAIL    $key is declared by the store and missing from KEYS"
		failed=1
	fi
done
echo "declared by the store: $(printf '%s\n' "$declared" | grep -c .) settings; checked: $(printf '%s\n' $KEYS | grep -c .)"

for key in $KEYS; do
    found=$(readers_of "$key")
    if [ -n "$found" ]; then
        first=$(printf '%s\n' "$found" | head -1 | cut -d: -f1-2)
        printf 'read    %-20s %s (%s more)\n' "$key" "$first" "$(printf '%s\n' "$found" | wc -l)"
        # An exception that is no longer needed must go.
        if printf '%s\n' "$KNOWN_UNREAD" | grep -q "^$key:"; then
            echo "FAIL    $key is listed as unread, but it has a reader now: remove it from KNOWN_UNREAD"
            failed=1
        fi
    else
        reason=$(printf '%s\n' "$KNOWN_UNREAD" | grep "^$key:" | cut -d: -f2- || true)
        if [ -n "$reason" ]; then
            printf 'unread  %-20s %s\n' "$key" "$reason"
        else
            printf 'FAIL    %-20s written by the settings app and read by nothing\n' "$key"
            unread=$((unread + 1))
            failed=1
        fi
    fi
done

# The debt, counted. A list that is allowed to be any length is a list that grows;
# this prints the number so that it has to shrink rather than merely stay valid.
exceptions=$(printf '%s\n' "$KNOWN_UNREAD" | grep -c ':' || true)
echo "exceptions: $exceptions (a key may sit here only until its reader lands)"

if [ "$failed" -ne 0 ]; then
    echo
    echo 'A setting with no reader is a control that lies. Give it a reader, or disable it with a line saying what is missing.'
    exit 1
fi
echo 'every setting the window writes is read somewhere outside it'
