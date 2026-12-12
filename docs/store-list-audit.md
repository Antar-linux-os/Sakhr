# Auditing the store's list

`src/apps/store/categories.cpp` is a claim about this machine: every name on it
should be a program that installs here and opens here. This is how that claim was
last checked, so the next person can check it again instead of trusting it.

The first audit, 12 December 2026, found p7zip (removed from Alpine before 3.25),
feh (an "open with" entry, not a launcher), three programs the image does not
ship where it ships others (gpicview, xarchiver, and no PDF reader at all), and no
calculator anywhere.

## What the audit needs

A clean Alpine root of the release the image uses, with the entries installed
from the official main and community repositories. Not the build chroot: that one
is Debian and answers a different question.

```sh
curl -fsSL -o mini.tar.gz https://dl-cdn.alpinelinux.org/alpine/v3.25/releases/x86_64/alpine-minirootfs-3.25.0-x86_64.tar.gz
mkdir -p root && tar -xzf mini.tar.gz -C root
printf '%s\n' "https://dl-cdn.alpinelinux.org/alpine/v3.25/main" \
              "https://dl-cdn.alpinelinux.org/alpine/v3.25/community" > root/etc/apk/repositories
```

Then `apk add` the entries plus `xvfb openbox xdotool xwininfo xterm dbus
dbus-x11 font-dejavu font-noto-arabic mesa-dri-gallium`.

## The assertion

Not "the binary exists". Launch the program the way the session launches it — its
own `.desktop` `Exec` line, or the binary where the package ships no entry — then
wait for a **new viewable window** on a running X server, take a screenshot, and
close it.

```sh
vis() { xdotool search --onlyvisible --name '.*' 2>/dev/null | sort; }
vis > before.ids
$cmd &                                  # the Exec line, field codes stripped
for i in $(seq 30); do sleep 1
  new=$(vis | grep -vxF -f before.ids | head -1) && [ -n "$new" ] && break
done
import -window root "shot-$name.png"    # and look at it
```

`xdotool search --onlyvisible` is the right filter and `xwininfo -root -children`
is not: Qt creates unmapped helper windows ("Qt Selection Owner") the instant an
app starts, and a check that counts those passes for a program that never drew.

## What the rig cannot answer, and why

- **It runs as root, and it cannot become anyone else.** The container maps only
  uid 0, so inside the chroot `setuid(1000)` fails with `EINVAL`,
  `chroot --userspec` fails at `setgroups`, `su` fails the same way, and a nested
  user namespace is refused. Consequences: anything that refuses to run as root
  (vlc) or warns about it (mousepad's red banner) shows the rig, not the image.
  The desktop session itself runs as `antar` (uid 1000) — the init script starts X
  as root and drops to that user for the session — so a root-only result here
  proves nothing about what a person sees. Test those programs on a real boot, as
  `antar`.
- **No ptys.** `xterm` reports "not enough ptys", so a terminal program cannot be
  shown in its own window. qterminal does allocate one and opens a window, which
  is how `htop` was shown; the terminal area stays black because the rig's `TERM`
  is `dumb`.
- **No disk device nodes**, so gparted opens and then reports it cannot stat
  `/dev/vda`. That dialog is the rig's, not the entry's.

## The two rules that came out of it

1. Every name must exist in the Alpine release the image uses. `apk` is a
   substring search, so a name that no longer exists shows up as an empty
   category rather than an error, which is why this has to be checked by hand.
2. An entry that installs but cannot open on this machine does not go on the
   list, whatever its reputation elsewhere.

## Traps this window has taught us

- **A value set and then overwritten is the same bug as a guard checked and then
  ignored.** `renderRows()` styled the «مش معروف» chip and then called
  `setStyleSheet(buttonChrome())` two lines later, which put the button face back.
  The check passed, the frame looked plausible, and the state was still drawn as a
  control people would press. When a style, a key or a guard matters, look at the
  last write to it, not the first.
- **An absence of data drawn as a fact.** A failed `apk info -v` used to mean
  "nothing is installed", so every row offered تسطيب on a machine that might have
  had the package. The window now has a third state for "I could not ask", and a
  retry that repeats itself rather than degrading.
- **Anything that depends on PATH can fail on a graphical session.** `apk` is
  `/sbin/apk`, and a session started by a display manager does not necessarily
  carry `/sbin`. `packages::tool()` looks in the standard places as well.
