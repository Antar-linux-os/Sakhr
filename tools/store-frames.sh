#!/bin/sh
# المتجر's frames, at 1024x768 like the other windows' frames. A stranger can run
# this: build the tree, then
#
#   tools/store-frames.sh build/src/apps/store/sakhr-store docs/screenshots
#
# The first argument is the binary, the second where the PNGs go. No display is
# needed, and no package manager: a stand-in apk answers, so the frame shows what
# a real machine would list without touching this one.
set -eu

APP="${1:-build/src/apps/store/sakhr-store}"
OUT="${2:-docs/screenshots}"
SIZE="${SAKHR_FRAME_SIZE:-1024x768}"

if [ ! -x "$APP" ]; then
    echo "store-frames: $APP is not executable (build it first)" >&2
    exit 1
fi
mkdir -p "$OUT"

WORK="${TMPDIR:-/tmp}/sakhr-store-frames-$$"
rm -rf "$WORK"
mkdir -p "$WORK/bin" "$WORK/home/.config"
trap 'rm -rf "$WORK"' EXIT

cat > "$WORK/bin/apk" <<'SH'
#!/bin/sh
case "$1" in
  search)
    case "$3" in
      firefox) printf 'firefox-128.5.0-r0 - Fast, private browser\nfirefox-esr-115.11.0-r0 - Extended support release\n' ;;
      mpv) printf 'mpv-0.39.0-r1 - Video player\n' ;;
      audacious) printf 'audacious-4.4.0-r0 - Music player\n' ;;
      *) printf 'error: no such package\n' >&2; exit 1 ;;
    esac
    ;;
  info)
    # mpv is on the machine already, so the category frame shows a row that is
    # installed beside one that is not: the state in words, and شيل instead of
    # تسطيب. A store where every row says تسطيب is lying about half of them.
    if [ "$2" = "-v" ]; then printf 'musl-1.2.5-r0\nbusybox-1.37.0-r0\nmpv-0.39.0-r1\n'; fi
    if [ "$2" = "-s" ]; then printf '%s installed size:\n11.8 MiB\n' "$3"; fi
    ;;
  add)
    if [ "$2" = "--simulate" ]; then
      printf '(1/2) Installing %s (128.5.0-r0)\n(2/2) Installing libxul (128.5.0-r0)\nOK: 1 MiB in 2 packages\n' "$3"
    fi
    ;;
esac
exit 0
SH
chmod +x "$WORK/bin/apk"
PATH="$WORK/bin:$PATH"
export PATH

if [ -z "${SAKHR_WALLPAPER:-}" ] && [ -f data/wallpaper.jpg ]; then
    SAKHR_WALLPAPER="$(pwd)/data/wallpaper.jpg"
    export SAKHR_WALLPAPER
fi
QT_QPA_PLATFORM=offscreen
export QT_QPA_PLATFORM

shoot() { # name, then the options
    name="$1"
    shift
    echo "store-frames: $name"
    "$APP" --home "$WORK/home" --size "$SIZE" --screenshot "$OUT/$name" "$@" >/dev/null 2>&1
}

shoot store-01-system.png --section system
shoot store-02-category.png --category 1
shoot store-03-search.png --search firefox
shoot store-04-empty.png --search zzz-nothing

echo "store-frames: wrote $(ls "$OUT" | grep -c '^store-0') frames to $OUT"
