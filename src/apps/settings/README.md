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
  so instead of showing a slider that does nothing. The mode list comes from the
  session itself, through `wlr-randr --json` on Wayland or `xrandr --query` on
  X11, never from a table we carry, and a mode the session refuses is reported
  with the session's own words. A change is guarded: a 15-second countdown
  offers the new mode and puts the old one back unless the person confirms they
  can see it, and a detached watchdog restores the old mode even if this app
  dies first. A session with neither tool says so instead of offering a list.
  The real thing gets proven on the bare-Alpine session VM the Home task is
  building; until that exists this path is only exercised against a stand-in.
- **الشبكة**: the wired interfaces come from the kernel's own
  `/sys/class/net` (name, carrier, IPv4), so the cable half works on a bare
  install with no daemon. The Wi-Fi list comes from the manager the distro
  ships: `nmcli` today, and the page names `connmanctl` or `iwctl` when it finds
  one of those instead of showing an empty list. A network the manager refuses
  is reported in the manager's own words, and a passphrase goes to `nmcli` on
  stdin, never in argv where `/proc` would show it to every user. Airplane mode
  is rfkill's soft block, written straight to `/dev/rfkill`, with no daemon in
  between; a machine with no radio says so instead of offering a switch that
  does nothing. The proxy row is not built and says so.
- **الحساب**: the local account, no cloud and nothing synced. The name is the
  one the shell shows (the start menu's greeting), stored exactly as typed in
  `settings.conf`: Arabic or Latin, spaces and all, with the field running right
  to left so an Arabic name types the way it is written. Only the ends are
  trimmed. The login name is read from the system and never edited here. The
  password is the system's own prompt, and the page says so rather than storing
  one.
- **الشريط**: the panel's two buttons. Each row is a picker over the machine's
  own desktop entries (installed programs, `NoDisplay` ones left out), and the
  first choice is «فاضي»: no button. A choice is written to `panel/pinned0` and
  `panel/pinned1` in `settings.conf`, which is where the panel reads them, and
  the store is synced so the button changes without a restart. The page exists
  on its own because عام is full: adding two rows there needed 453px of a 362px
  pane, which the settings check measures.
- **عن صخر**: the shell's version, the Qt version it is running on, the libfm-qt
  version it was built against, the licence and the distro. No telemetry, and
  the page says so.

## What is a stub

Two rows are not built and say so in the window itself: **الدخول التلقائي** on
الحساب (it belongs to whichever login manager the image ships), and **البروكسي**
on الشبكة. The proxy waits on a decision for the packaging work: where a
system-wide proxy lives depends on which network daemon the image ships, and a
proxy field that half the apps ignore is worse than an honest row. The picture
is read from `~/.face` and choosing one comes with that row.

## Checking it

```sh
build/src/apps/settings/sakhr-settings-app --selftest /tmp/sakhr-settings-check
```

92 checks, headless, in a throwaway home: the window size and direction, the
category order, the title bar text, the two appearance controls writing the
store and the file, weak mode overruling them, the two language switches, the
stub pages saying what they hold, the About page naming Qt and libfm-qt, and the resolution path against a
stand-in `wlr-randr`: the session's modes are listed, a refused mode is reported
with its message, and an unconfirmed change puts the old mode back on timeout.
The network page runs against a stand-in `nmcli`, a made-up `/sys/class/net` and
a made-up rfkill tree: the list parses, a refused network is reported, the
passphrase is on stdin and not in argv, the cable reads as plugged in, and the
airplane switch writes one rfkill event per radio. الحساب is checked with an
Arabic name and with a Latin one that has a space, both read back letter for
letter from the field and from `settings.conf`.

Frames at 1024x768:

```sh
tools/settings-frames.sh build/src/apps/settings/sakhr-settings-app docs/screenshots
```
