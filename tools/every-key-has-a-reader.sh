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
KEYS="effectsEnabled transparencyPercent weakMode weakModeNow arabicDigits hijriCalendar displayName pinnedCommand"

# Written and not read yet, with who is making it real. An entry here must be
# removed as soon as its reader lands, and the last check below fails if it is
# not: a list of exceptions that quietly stays correct is how this rots.
KNOWN_UNREAD="arabicDigits:the panel clock reads it in the Home agent's pass
hijriCalendar:the panel date reads it in the Home agent's pass
displayName:the lock screen shows it, and there is no lock screen yet"

# A reader is a call on a settings object, not any line containing the word:
# libfm's own displayName() is not a reader of our display name, and a grep that
# cannot tell them apart is a check nobody can trust.
readers_of() {
    grep -rnE "(settings|store|m_settings|m_store|store_)\s*(->|\.)\s*$1\b" \
        --include='*.cpp' --include='*.h' src \
        | grep -v '^src/apps/settings/' \
        | grep -v '^src/core/settingsstore' \
        || true
}

unread=0
failed=0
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

if [ "$failed" -ne 0 ]; then
    echo
    echo 'A setting with no reader is a control that lies. Give it a reader, or disable it with a line saying what is missing.'
    exit 1
fi
echo 'every setting the window writes is read somewhere outside it'
