# تطبيق الإعدادات / The Settings app

The Settings window the concept draws: «الإعدادات — المظهر», in the same frame
as the file manager (the three-dot title bar, the light grey window, RTL
throughout), on the shell's own tokens.

Build it with the rest of the tree:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build/src/apps/settings/sakhr-settings-app
```

It needs nothing but Qt 6 and `sakhr_core`/`sakhr_ui`. The libfm-qt version on
the About page is read by CMake through pkg-config when the engine is installed,
and the page says so when it is not.

## What works

- The category list in the concept's order: **عام، المظهر، الشاشة، الشبكة،
  الحساب**, then **عن صخر** below a hairline. The five the concept draws stay
  five; the sixth is the About page, because it has to name the versions.
- The title bar follows the category: «الإعدادات — المظهر» and so on.
- **المظهر**: the animation switch and the transparency slider. Both write
  `SettingsStore`, so they land in `~/.config/sakhr/settings.conf` and the
  panel's quick settings see the same value at once.
- **عام**: Arabic digits, the Hijri calendar and weak-device mode. Weak mode
  overrules both appearance controls, and the المظهر page follows it back.
- **الشاشة**: the panel's brightness through the kernel's own
  `/sys/class/backlight` device (no daemon, same code on Wayland and X11), with
  the current mode read from the screen. A machine with no backlight device says
  so instead of showing a slider that does nothing. Changing the resolution
  needs `wlr-randr` (Wayland) or `xrandr` (X11), which the page says out loud;
  it does not pretend to set a mode it cannot.
- **عن صخر**: the shell's version, the Qt version it is running on, the libfm-qt
  version it was built against, the licence and the distro. No telemetry, and
  the page says so.

## What is a stub

**الشبكة** and **الحساب** are pages that say what they will hold (wi-fi, cable,
proxy and flight mode; the local account and its password). Nothing behind them
is wired yet. They are marked as stubs in the window itself, not only here.

## Checking it

```sh
build/src/apps/settings/sakhr-settings-app --selftest /tmp/sakhr-settings-check
```

43 checks, headless, in a throwaway home: the window size and direction, the
category order, the title bar text, the two appearance controls writing the
store and the file, weak mode overruling them, the two language switches, the
stub pages saying what they hold, and the About page naming Qt and libfm-qt.

Frames at 1024x768:

```sh
tools/settings-frames.sh build/src/apps/settings/sakhr-settings-app docs/screenshots
```
