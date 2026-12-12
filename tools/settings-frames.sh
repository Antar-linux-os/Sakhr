#!/bin/sh
# The Settings app's frames, at 1024x768, exactly as the concept's screen is
# sized. A stranger can run this: build the tree, then
#
#   tools/settings-frames.sh build/src/apps/settings/sakhr-settings-app docs/screenshots
#
# The first argument is the binary, the second where the PNGs go. No display is
# needed: the app renders the window itself and paints it on the concept's flat
# black desktop with the emblem behind it.
set -eu

APP="${1:-build/src/apps/settings/sakhr-settings}"
OUT="${2:-docs/screenshots}"
SIZE="${SAKHR_FRAME_SIZE:-1024x768}"

if [ ! -x "$APP" ]; then
    echo "settings-frames: $APP is not executable (build it first)" >&2
    exit 1
fi
mkdir -p "$OUT"

# A stand-in home, so a frame never depends on the machine's own settings and
# the About page shows the defaults.
HOME_DIR="${TMPDIR:-/tmp}/sakhr-settings-frames-$$"
rm -rf "$HOME_DIR"
mkdir -p "$HOME_DIR/.config/sakhr"
# The account page shows the name the shell would show. An Arabic name with two
# words, so the frame shows the field the way a person here would see it.
printf '[account]\nname=%s\n\n[panel]\npinned0=firefox\n' 'سالم عبد الله' \
    > "$HOME_DIR/.config/sakhr/settings.conf"
trap 'rm -rf "$HOME_DIR"' EXIT

# The build machine has no backlight device, so the frame would show the
# "no device" line on الشاشة instead of the slider a laptop shows. A stand-in
# device is written here and pointed at, and the report says the frame was taken
# against it.
mkdir -p "$HOME_DIR/backlight/intel_backlight"
echo 1000 > "$HOME_DIR/backlight/intel_backlight/max_brightness"
echo 620 > "$HOME_DIR/backlight/intel_backlight/brightness"
SAKHR_BACKLIGHT_ROOT="$HOME_DIR/backlight"
export SAKHR_BACKLIGHT_ROOT

# The same for the resolution list: no wlr-randr on a build machine either, so a
# stand-in answers --json and the frame shows the list a wlroots session shows.
mkdir -p "$HOME_DIR/bin"
cat > "$HOME_DIR/bin/wlr-randr" <<'SH'
#!/bin/sh
[ "$1" = "--json" ] && cat <<'JSON'
[{"name":"eDP-1","enabled":true,"modes":[
 {"width":1920,"height":1080,"refresh":60.0,"current":true,"preferred":true},
 {"width":1600,"height":900,"refresh":60.0,"current":false,"preferred":false},
 {"width":1280,"height":720,"refresh":60.0,"current":false,"preferred":false}]}]
JSON
exit 0
SH
chmod +x "$HOME_DIR/bin/wlr-randr"

# And a stand-in NetworkManager for the Wi-Fi list, so the frame shows the
# networks a real session would list instead of the "no manager" line.
cat > "$HOME_DIR/bin/nmcli" <<'SH'
#!/bin/sh
case "$*" in
  *"wifi list"*)
    cat <<'LIST'
*:Cafe\:Guest:74:WPA2
:Neighbour:41:WPA2
LIST
    ;;
esac
exit 0
SH
chmod +x "$HOME_DIR/bin/nmcli"
PATH="$HOME_DIR/bin:$PATH"
export PATH

# A made-up /sys/class/net and rfkill: one cable that is plugged in, one
# wireless interface, and two radios that are on. The frame never depends on
# what the build machine's own hardware happens to be.
mkdir -p "$HOME_DIR/net/enp1s0" "$HOME_DIR/net/wlan0/wireless" "$HOME_DIR/rfkill/rfkill0" \
         "$HOME_DIR/rfkill/rfkill1"
echo up > "$HOME_DIR/net/enp1s0/operstate"
echo 1 > "$HOME_DIR/net/enp1s0/carrier"
echo up > "$HOME_DIR/net/wlan0/operstate"
echo 1 > "$HOME_DIR/net/wlan0/carrier"
echo wlan > "$HOME_DIR/rfkill/rfkill0/type"
echo 0 > "$HOME_DIR/rfkill/rfkill0/soft"
echo bluetooth > "$HOME_DIR/rfkill/rfkill1/type"
echo 0 > "$HOME_DIR/rfkill/rfkill1/soft"
: > "$HOME_DIR/rfkill-device"
# A small set of desktop entries, so the الشريط page shows the pickers a real
# machine would have instead of two empty lists.
mkdir -p "$HOME_DIR/applications"
printf '[Desktop Entry]\nType=Application\nName=Firefox\nExec=firefox %%u\n' \
    > "$HOME_DIR/applications/firefox.desktop"
printf '[Desktop Entry]\nType=Application\nName=الملفات\nExec=sakhr-filemanager %%f\n' \
    > "$HOME_DIR/applications/files.desktop"
printf '[Desktop Entry]\nType=Application\nName=الطرفية\nExec=foot\n' \
    > "$HOME_DIR/applications/terminal.desktop"
SAKHR_APPLICATIONS_DIRS="$HOME_DIR/applications"
export SAKHR_APPLICATIONS_DIRS

SAKHR_NET_ROOT="$HOME_DIR/net"
SAKHR_RFKILL_ROOT="$HOME_DIR/rfkill"
SAKHR_RFKILL_DEVICE="$HOME_DIR/rfkill-device"
export SAKHR_NET_ROOT SAKHR_RFKILL_ROOT SAKHR_RFKILL_DEVICE
# Offscreen, and no WAYLAND_DISPLAY: Qt would otherwise look for a Wayland
# plugin this machine does not have.
QT_QPA_PLATFORM=offscreen
export QT_QPA_PLATFORM

# The interface's logo, the same file the panel and the start menu draw, so the
# عن صخر row in the frame is the real mark and not the wallpaper fallback.
if [ -z "${SAKHR_LOGO:-}" ] && [ -f data/logo.png ]; then
    SAKHR_LOGO="$(pwd)/data/logo.png"
    export SAKHR_LOGO
fi

# The emblem the desktop is drawn around, when the tree has it.
if [ -z "${SAKHR_WALLPAPER:-}" ] && [ -f data/wallpaper.jpg ]; then
    SAKHR_WALLPAPER="$(pwd)/data/wallpaper.jpg"
    export SAKHR_WALLPAPER
fi

# Page index, file name: the concept's page first, then the rest of the window.
shoot() {
    echo "settings-frames: $2"
    "$APP" --screenshot "$OUT/$2" --size "$SIZE" --page "$1" --home "$HOME_DIR" \
        >/dev/null 2>&1
}

# Page index, file name. The stack is in the sidebar's order: عام 0، المظهر 1،
# الشاشة 2، الشريط 3، الشبكة 4، الحساب 5، then عن صخر 6.
shoot 1 settings-01-appearance.png
shoot 0 settings-02-general.png
shoot 2 settings-05-screen.png
shoot 4 settings-03-network.png
shoot 5 settings-06-account.png
shoot 3 settings-07-panel.png
shoot 6 settings-04-about.png

echo "settings-frames: wrote $(ls "$OUT" | grep -c '^settings-0') frames to $OUT"
