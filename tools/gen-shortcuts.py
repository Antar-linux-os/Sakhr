#!/usr/bin/env python3
"""Generate docs/shortcuts.md from the files that decide the answer.

The document used to be written by hand, and on 12 December it said "bound" for
two keys that were bound by nobody: Super+arrows and Super+D had been dead since
the shell's grab swallowed them, and the table said they worked for four commits
while the probe was red. A document that is written next to the code drifts away
from it, so this one is generated from:

  src/core/shortcuts.cpp   the rows: id, keys, action, owner, declared state
  src/core/shortcuts.cpp   commandFor(): which rows the shell can actually run
  src/main.cpp             whether the shell grabs bare Super on X11
  data/openbox/rc.xml      what the X11 window manager binds
  data/labwc/rc.xml        what the Wayland compositor binds
  data/xkb-options         the keyboard options the session applies
  tools/keys-probe.sh      the check that runs per row, with its own words

Every row has to be accounted for by all of them, and the script exits non-zero
when a source contradicts the table, when two owners hold one key, or when a row
is not checked at all. Silence is the failure: a row the probe never mentions is
a row nobody is watching.

Run with --check to compare instead of writing (that is what CI does).
"""

import argparse
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read(rel):
    path = os.path.join(ROOT, rel)
    with open(path, encoding="utf-8") as handle:
        return handle.read()


class Failure(Exception):
    pass


# --- the table -------------------------------------------------------------

ROW_RE = re.compile(
    r'^\s*row\("([^"]*)",\s*"([^"]*)",\s*"([^"]*)",\s*"([^"]*)",\s*"([^"]*)"\),\s*$'
)


def parse_rows(source):
    body = source.split("QVector<Shortcut> Shortcuts::all()", 1)
    if len(body) != 2:
        raise Failure("src/core/shortcuts.cpp has no Shortcuts::all()")
    body = body[1].split("\n}", 1)[0]
    rows = []
    for number, line in enumerate(body.splitlines(), start=1):
        stripped = line.strip()
        if not stripped or stripped.startswith("//") or stripped in ("{", "return {", "};", "}"):
            continue
        match = ROW_RE.match(line)
        if not match:
            raise Failure(
                "src/core/shortcuts.cpp line %d of Shortcuts::all() is not a row this "
                "generator can read: %s" % (number, stripped)
            )
        ident, keys, action, owner, state = match.groups()
        rows.append(
            {"id": ident, "keys": keys, "action": action, "owner": owner, "state": state}
        )
    if not rows:
        raise Failure("src/core/shortcuts.cpp lists no rows")
    return rows


def parse_command_for(source):
    """The ids the shell can run, read from commandFor() the same way it runs them."""
    explicit = set(re.findall(r'id == QLatin1String\("([^"]*)"\)', source))
    patterns = re.findall(r'id\.startsWith\(QLatin1String\("([^"]*)"\)\)', source)
    return explicit, patterns


def resolvable(ident, explicit, patterns):
    if ident in explicit:
        return True
    for pattern in patterns:
        if pattern == "win-" and len(ident) == 5 and ident[4].isdigit():
            return True
        if pattern == "lang-" and ident.startswith("lang-"):
            return True
    return False


# --- the compositors -------------------------------------------------------

KEYBIND_RE = re.compile(r'<keybind\s+key="([^"]+)"')

# What each row's key is called in a compositor's own config. A row that names a
# compositor as its owner has to be found here, under one of these names, or the
# row is not bound however the table spells it.
COMPOSITOR_KEYS = {
    "win": ["Super_L"],
    "win-d": ["W-d"],
    "win-arrows": ["W-Left", "W-Right", "W-Up", "W-Down"],
    "alt-tab": ["A-Tab"],
    "alt-f4": ["A-F4"],
}


def parse_keybinds(source):
    return set(KEYBIND_RE.findall(source))


def shell_grabs_bare_super(source):
    if re.search(r"superKey\.install\(&error,\s*true\)", source):
        return True
    if re.search(r"superKey\.install\(&error,\s*false\)", source):
        return False
    raise Failure("src/main.cpp no longer says whether the shell grabs bare Super")


# --- the keyboard options --------------------------------------------------

def parse_xkb_options(source):
    text = " ".join(source.split())
    return text


def xkb_has(options, name):
    return name in options


def xkb_layouts(options):
    match = re.search(r"-layout\s+(\S+)", options)
    if not match:
        return []
    return [item for item in match.group(1).split(",") if item]


# --- the probe -------------------------------------------------------------

# A check is a pass/fail/skip call with a literal id. The line may carry anything
# before it - a case branch (`1) pass ...`), an `&&`, an `if` - so only the call and
# its two strings matter.
CALL_RE = re.compile(r'(?:^|\s)(pass|fail|skip)\s+"([^"$]*)"\s+"([^"]*)"')
DYN_CALL_RE = re.compile(r'(?:^|\s)(pass|fail|skip)\s+"\$id"\s+"([^"]*)"')
ROW_LOOP_RE = re.compile(r'^\s*for\s+row\s+in\s+((?:"[^"]*"\s*)+)', re.M)
ID_LOOP_RE = re.compile(r'^\s*for\s+id\s+in\s+([^\n;]+?)\s*[;\n]', re.M)


def parse_probe(source):
    """id -> the words the probe prints for it, and every id it mentions.

    Read in order, because a loop checks a list of rows with one call: the ids in a
    `for` list belong to the first pass/fail/skip "$id" that follows it, and a row
    checked by a literal call gets that call's own words. A pass is what the check
    is for, so it wins over the fail that shares its id.
    """
    checks = {}
    pending = []
    for line in source.splitlines():
        loop = ROW_LOOP_RE.match(line)
        if loop:
            pending = [item.split(":", 1)[0] for item in re.findall(r'"([^"]*)"', loop.group(1))]
            continue
        loop = ID_LOOP_RE.match(line)
        if loop:
            pending = [item for item in loop.group(1).split()
                       if re.fullmatch(r"[a-z0-9.\-]+", item)]
            continue
        if re.match(r'^\s*(?:for|done|if|then|else|fi|case|esac)\b', line):
            continue
        call = DYN_CALL_RE.search(line)
        if call and pending:
            verb, text = call.groups()
            for ident in pending:
                if ident not in checks or (verb == "pass" and checks[ident][0] != "pass"):
                    checks[ident] = (verb, text)
            if verb == "skip":
                pending = []
            continue
        for verb, ident, text in CALL_RE.findall(line):
            if not ident:
                continue
            if ident not in checks or (verb == "pass" and checks[ident][0] != "pass"):
                checks[ident] = (verb, text)
    return {ident: text for ident, (_, text) in checks.items()}, set(checks)


# --- the document ----------------------------------------------------------

HEADER = """# الاختصارات — الجدول متولّد من الإعداد

**الملف ده متولّد، متعدّلوش بإيدك.** `tools/gen-shortcuts.py` بيقراه من الملفات اللي
بتحدد الإجابة: الجدول من `src/core/shortcuts.cpp`، ومين بيملك المفتاح من
`data/openbox/rc.xml` و`data/labwc/rc.xml` و`src/main.cpp`، وخيارات الكيبورد من
`data/xkb-options`، والتحقق من `tools/keys-probe.sh`. الـ CI بيعيد توليده ويفشل لو
الملف اتغيّر، فالسطر اللي هنا هو اللي الإعداد بيعمله فعلاً.

الأعمدة أربعة: الاختصار، ومين بيملكه، وحالته، والبروب بيتأكد من إيه بكلامه هو.

| الاختصار | مين بيملكه | الحالة | البروب بيتأكد من إيه |
| --- | --- | --- | --- |
"""


def cell(text):
    return text.replace("|", "\\|")


def build(rows, context):
    explicit, patterns = context["command_for"]
    xkb = context["xkb"]
    openbox = context["openbox"]
    labwc = context["labwc"]
    probe_checks = context["probe_checks"]
    grabs_super = context["grabs_super"]

    lines = []
    gaps = []
    counts = {"bound": 0, "stub": 0, "none": 0, "app": 0, "partly": 0}

    for row in rows:
        ident = row["id"]
        owner = row["owner"]
        declared = row["state"]
        where = []

        if owner == "shell":
            if not resolvable(ident, explicit, patterns):
                raise Failure(
                    "row %s says the shell owns it, but commandFor() has no action for it"
                    % ident
                )
            where = ["صخر"]
            state = "مربوط"
        elif owner == "compositor":
            names = COMPOSITOR_KEYS.get(ident)
            if not names:
                raise Failure(
                    "row %s is owned by a compositor but the generator does not know what "
                    "its key is called there" % ident
                )
            have = []
            missing = []
            for compositor, binds in (("openbox", openbox), ("labwc", labwc)):
                if all(name in binds for name in names):
                    have.append(compositor)
                else:
                    missing.append(compositor)
            where = ["الكومبوزيتور (%s)" % " و".join(have)] if have else []
            if not have:
                state = "مش مربوط — مفيش binding في أي كومبوزيتور (%s)" % ", ".join(names)
            elif missing:
                state = "مربوط على %s بس — مش مربوط على %s" % (" و".join(have), " و".join(missing))
                gaps.append((ident, "مش مربوط على %s" % " و".join(missing)))
            else:
                state = "مربوط"
        elif owner == "xkb":
            option = {
                "lang-alt-shift": "grp:alt_shift_toggle",
                "lang-ctrl-shift": "grp:ctrl_shift_toggle",
            }.get(ident)
            if not option:
                raise Failure("row %s is owned by xkb but has no option name here" % ident)
            if xkb_has(xkb, option):
                where = ["XKB في الجلسة (`%s`)" % option]
                state = "مربوط"
            else:
                where = ["XKB"]
                state = "مش مربوط — `%s` مش في `data/xkb-options`" % option
                gaps.append((ident, "الجلسة مش بتفعّل `%s`" % option))
        elif owner == "app":
            where = ["التطبيق"]
            state = "على التطبيق"
        elif owner == "none":
            where = ["مفيش"]
            state = "مش في النسخة الأولى"
        else:
            raise Failure("row %s has an owner this generator does not know: %s" % (ident, owner))

        # The bare Windows key is one key with one owner, and the shell's own grab
        # is what makes it the shell's on X11. If both the shell and the window
        # manager hold it, every Super+letter goes to whoever grabbed first.
        if ident == "win":
            if grabs_super and "Super_L" in openbox:
                raise Failure(
                    "one owner per key is broken: the shell grabs bare Super on X11 and "
                    "data/openbox/rc.xml binds Super_L as well"
                )
            if grabs_super:
                where = ["صخر على X11 (grab)، الكومبوزيتور على Wayland"]
                state = "مربوط"

        if declared == "bound" and state != "\u0645\u0631\u0628\u0648\u0637":
            raise Failure(
                "row %s is declared bound in src/core/shortcuts.cpp, and the sources say: %s"
                % (ident, state)
            )
        if declared == "bound":
            counts["bound"] += 1
            if state != "مربوط":
                counts["partly"] += 1
        else:
            counts[declared] = counts.get(declared, 0) + 1

        check = probe_checks.get(ident)
        if check is None:
            raise Failure(
                "row %s is not checked by tools/keys-probe.sh: a row nobody checks is a "
                "row nobody is watching" % ident
            )
        lines.append(
            "| %s | %s | %s | `%s` — %s |"
            % (
                cell(row["keys"]),
                cell("، ".join(where)),
                cell(state),
                cell(ident),
                cell(check),
            )
        )

    footer = [
        "",
        "## الحصيلة",
        "",
        "الصفوف: %d — مربوط: %d، الأمر بيتنفّذ والتطبيق مش مبني: %d، على التطبيق: %d، "
        "مش في النسخة الأولى: %d."
        % (
            len(rows),
            counts["bound"],
            counts["stub"],
            counts["app"],
            counts["none"],
        ),
    ]
    if gaps:
        footer += ["", "## فروق بين الكومبوزيتورين، مكتوبة مش مخفية", ""]
        for ident, why in gaps:
            footer.append("- **%s**: %s." % (ident, why))
    else:
        footer += ["", "مفيش صف مربوط على كومبوزيتور ومش مربوط على التاني."]
    return HEADER + "\n".join(lines) + "\n" + "\n".join(footer) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="fail if the file is stale")
    parser.add_argument("--dump", help="the shell's --shortcuts-dump, to cross-check the table")
    args = parser.parse_args()

    try:
        table = read("src/core/shortcuts.cpp")
        main_cpp = read("src/main.cpp")
        rows = parse_rows(table)
        context = {
            "command_for": parse_command_for(table),
            "openbox": parse_keybinds(read("data/openbox/rc.xml")),
            "labwc": parse_keybinds(read("data/labwc/rc.xml")),
            "xkb": parse_xkb_options(read("data/xkb-options")),
            "grabs_super": shell_grabs_bare_super(main_cpp),
        }
        context["probe_checks"], probe_ids = parse_probe(read("tools/keys-probe.sh"))

        for ident in sorted(probe_ids):
            if ident not in {row["id"] for row in rows} and ident != "win-again" \
                    and ident != "no-dead-bindings":
                raise Failure(
                    "tools/keys-probe.sh checks %s, and the table has no such row: a check "
                    "for a row that is not written down is a check nobody reads" % ident
                )

        if len(xkb_layouts(context["xkb"])) < 2:
            raise Failure(
                "data/xkb-options sets %d layout(s); switching the layout needs at least two"
                % len(xkb_layouts(context["xkb"]))
            )

        if args.dump:
            seen = []
            with open(args.dump, encoding="utf-8") as handle:
                for line in handle:
                    if line.strip():
                        seen.append(line.split("\t")[0])
            if seen != [row["id"] for row in rows]:
                raise Failure(
                    "the shell's own dump lists %s and the source lists %s"
                    % (seen, [row["id"] for row in rows])
                )

        document = build(rows, context)
    except Failure as error:
        print("gen-shortcuts: %s" % error, file=sys.stderr)
        return 1

    path = os.path.join(ROOT, "docs/shortcuts.md")
    if args.check:
        try:
            current = open(path, encoding="utf-8").read()
        except FileNotFoundError:
            current = ""
        if current != document:
            print(
                "gen-shortcuts: docs/shortcuts.md does not match the sources; run "
                "tools/gen-shortcuts.py and commit the result",
                file=sys.stderr,
            )
            return 1
        print("gen-shortcuts: docs/shortcuts.md matches the sources")
        return 0

    with open(path, "w", encoding="utf-8") as handle:
        handle.write(document)
    print("gen-shortcuts: wrote docs/shortcuts.md (%d rows)" % len(rows))
    return 0


if __name__ == "__main__":
    sys.exit(main())
