#!/bin/sh
# The frames in docs/screenshots, and the fixture they show.
#
#   sh tools/filemanager-frames.sh <path-to-sakhr-filemanager> <output-dir>
#
# The window is the concept's: 780x452 on the desktop for the first frame, the
# whole 1024x768 frame for the second so the grid can be seen reflowing, the
# search filtering in the third, the permanent-delete confirmation over the
# window in the fourth, and a second tab in the fifth. Every frame is 1024x768, and every one is the program's
# own rendering: nothing here is drawn by hand.
set -e

BIN=${1:?usage: filemanager-frames.sh <sakhr-filemanager> <output-dir>}
OUT=${2:?usage: filemanager-frames.sh <sakhr-filemanager> <output-dir>}
WORK=$(mktemp -d)
HOME_DIR="$WORK/home"
FX="$WORK/fixture"

mkdir -p "$OUT" "$HOME_DIR/.config" "$FX/.config"
for d in "سطح المكتب" "التنزيلات" "المستندات" "الصور" "الموسيقى" "الفيديو" "خلفيات" "أرشيف" "قوالب"; do
    mkdir -p "$FX/$d"
done
# A real Arabic desktop resolves its places through user-dirs.dirs, so the
# sidebar shows الأماكن over the same folders the grid lists.
cat > "$FX/.config/user-dirs.dirs" <<'DIRS'
XDG_DESKTOP_DIR="$HOME/سطح المكتب"
XDG_DOWNLOAD_DIR="$HOME/التنزيلات"
XDG_DOCUMENTS_DIR="$HOME/المستندات"
XDG_PICTURES_DIR="$HOME/الصور"
XDG_MUSIC_DIR="$HOME/الموسيقى"
XDG_VIDEOS_DIR="$HOME/الفيديو"
XDG_TEMPLATES_DIR="$HOME/قوالب"
DIRS
printf 'دليل صخر: من الصفر لحد أول نسخة.\n' > "$FX/دليل صخر.pdf"
printf 'ملاحظات الاجتماع\n- الواجهة\n- الاختصارات\n' > "$FX/ملاحظات.txt"
printf '2026-12-11 بنينا مدير الملفات\n2026-12-11 شغّلنا الاختبارات\n' > "$FX/سجل.txt"
printf 'x\n' > "$FX/أرشيف/قديم.txt"
printf 'x\n' > "$FX/خلفيات/خلفية-1.png"
printf 'x\n' > "$FX/قوالب/قالب.txt"

"$BIN" --home "$FX" --screenshot "$OUT/fm-01-home.png" --size 1024x768 --window-size 780x452
"$BIN" --home "$FX" --screenshot "$OUT/fm-02-wide.png" --size 1024x768 --window-size 1024x768 \
       --select "ملاحظات.txt"
"$BIN" --home "$FX" --screenshot "$OUT/fm-03-search.png" --size 1024x768 --window-size 780x452 \
       --search "ملاحظات"
"$BIN" --home "$FX" --screenshot "$OUT/fm-04-delete.png" --size 1024x768 --window-size 780x452 \
       --select "سجل.txt" --with-delete-dialog
"$BIN" --home "$FX" --screenshot "$OUT/fm-05-tabs.png" --size 1024x768 --window-size 780x452 \
       --second-tab "$FX/أرشيف"

rm -rf "$WORK"
ls -l "$OUT"/fm-0*.png
