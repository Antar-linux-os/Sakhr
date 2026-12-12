#!/bin/sh
# One copy of the pane tokens, in core. This fails if an app defines its own
# again: the store, the settings window and the file manager read
# core/panetokens.h, and a fourth copy is how two windows end up a shade apart.
set -eu

BAD=$(grep -rnE \
    '(paneBg|paneTitle|paneSubtitle|rowDivider|rowLabel|rowDesc|noteBg|noteBorder|noteText|panePaddingH|panePaddingV|rowPaddingV|notePaddingH|notePaddingV|categoryItemHeight|categoryItemPadding|categoryItemGap|fontPaneTitle|fontPaneSubtitle|fontRowLabel|fontRowDesc|fontNote)[[:space:]]*(\{|=)[[:space:]]*(0x|QColor\{|[0-9])' \
    src/apps --include='*.h' --include='*.cpp' 2>/dev/null || true)

if [ -n "$BAD" ]; then
    echo "$BAD"
    echo
    echo 'An app defines a pane token of its own. It belongs in core/panetokens.h.'
    exit 1
fi

echo 'no app defines a pane token of its own; core/panetokens.h is the only copy'
