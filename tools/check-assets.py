#!/usr/bin/env python3
"""Structural checks for the files that are not compiled.

The shell is checked by building it and rendering a frame. The window
decoration theme and the session config are data, and a typo in either shows up
only when a session starts, so they are checked here instead: the theme must
carry the keys a window needs, every button mask must be a valid xbm whose bit
count matches its declared size, and both rc.xml files must parse.
"""

import os
import re
import sys
import xml.etree.ElementTree as ET

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

REQUIRED_THEME_KEYS = [
    "border.width",
    "padding.width",
    "padding.height",
    "window.active.title.bg",
    "window.active.title.bg.color",
    "window.active.label.text.color",
    "window.active.label.text.justify",
    "window.active.border.color",
    "window.inactive.title.bg",
    "window.inactive.title.bg.color",
    "window.inactive.label.text.color",
    "window.active.button.unpressed.image.color",
    "window.active.button.hover.image.color",
    "window.active.button.pressed.image.color",
    "window.inactive.button.unpressed.image.color",
    "menu.items.bg",
    "menu.items.text.color",
]

BUTTON_MASKS = ["close", "max", "max_toggled", "iconify"]

problems = []


def check_theme():
    theme_dir = os.path.join(ROOT, "data", "themes", "Sakhr", "openbox-3")
    therc = os.path.join(theme_dir, "themerc")
    if not os.path.isfile(therc):
        problems.append("missing %s" % therc)
        return

    values = {}
    with open(therc, encoding="utf-8") as fh:
        for number, line in enumerate(fh, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            if ":" not in line:
                problems.append("thermerc line %d is not a key: value pair" % number)
                continue
            key, value = line.split(":", 1)
            key = key.strip()
            value = value.strip()
            if not value:
                problems.append("thermerc line %d (%s) has no value" % (number, key))
            values[key] = value

    for key in REQUIRED_THEME_KEYS:
        if key not in values:
            problems.append("thermerc is missing %s" % key)

    for key in ("window.active.label.text.justify", "window.inactive.label.text.justify"):
        if values.get(key) != "right":
            problems.append("%s should be right, found %r" % (key, values.get(key)))

    for key, value in values.items():
        if key.endswith(".color") and not re.fullmatch(r"#[0-9a-fA-F]{6}", value):
            problems.append("%s is not a hex colour: %r" % (key, value))


def check_masks():
    theme_dir = os.path.join(ROOT, "data", "themes", "Sakhr", "openbox-3")
    for name in BUTTON_MASKS:
        path = os.path.join(theme_dir, name + ".xbm")
        if not os.path.isfile(path):
            problems.append("missing button mask %s.xbm" % name)
            continue
        text = open(path, encoding="utf-8").read()
        width = re.search(r"#define\s+%s_width\s+(\d+)" % name, text)
        height = re.search(r"#define\s+%s_height\s+(\d+)" % name, text)
        bits = re.search(r"%s_bits\[\]\s*=\s*\{(.*?)\}" % name, text, re.S)
        if not (width and height and bits):
            problems.append("%s.xbm is not a complete xbm" % name)
            continue
        w, h = int(width.group(1)), int(height.group(1))
        byte_count = len([v for v in bits.group(1).replace("\n", " ").split(",") if v.strip()])
        expected = ((w + 7) // 8) * h
        if byte_count != expected:
            problems.append("%s.xbm holds %d bytes, %dx%d needs %d"
                            % (name, byte_count, w, h, expected))


def check_xml():
    # The caption order is decided at runtime from the language, in the session script, into the
    # copy openbox is started with. A static layout that says one thing while the script says
    # another is how a title bar keeps the wrong order in one language and looks right in the
    # other, so both orders must exist in the one place that chooses.
    session_script = os.path.join(ROOT, "data", "sakhr-session")
    if os.path.isfile(session_script):
        session_text = open(session_script, encoding="utf-8").read()
        for needed, why in (
            ("layout=CMNL", "the Arabic caption order"),
            ("layout=NMCL", "the other caption order"),
            ("${LANG%%.*}", "reading the language"),
        ):
            if needed not in session_text:
                problems.append("data/sakhr-session lost %s (%s)" % (why, needed))
    else:
        problems.append("missing data/sakhr-session")
    for relative in ("data/labwc/rc.xml", "data/openbox/rc.xml"):
        path = os.path.join(ROOT, relative)
        if not os.path.isfile(path):
            problems.append("missing %s" % relative)
            continue
        try:
            ET.parse(path)
        except ET.ParseError as error:
            problems.append("%s does not parse: %s" % (relative, error))
            continue
        text = open(path, encoding="utf-8").read()
        if "<name>Sakhr</name>" not in text:
            problems.append("%s does not select the Sakhr theme" % relative)
        # The caption order follows the language, and sakhr-session writes the runtime copy with
        # CMNL for Arabic and NMCL otherwise, so either is a valid static value here. What must
        # not happen is a layout with no order at all, or a session that stopped deciding it.
        if "NMCL" not in text and "CMNL" not in text:
            problems.append("%s does not put the buttons at the left end" % relative)


def check_logo():
    """The interface's logo: a square PNG with an alpha channel, big enough to
    scale down to the 30 px button and up to the sizes a large surface asks for.
    """
    path = os.path.join(ROOT, "data", "logo.png")
    if not os.path.isfile(path):
        problems.append("missing data/logo.png")
        return
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        problems.append("data/logo.png is not a PNG")
        return
    if data[12:16] != b"IHDR":
        problems.append("data/logo.png has no IHDR chunk")
        return
    width = int.from_bytes(data[16:20], "big")
    height = int.from_bytes(data[20:24], "big")
    colour_type = data[25]
    if width != height:
        problems.append("data/logo.png is %dx%d, not square" % (width, height))
    if width < 96:
        problems.append("data/logo.png is only %d px, too small to scale from" % width)
    if colour_type != 6:
        problems.append("data/logo.png has no alpha channel (colour type %d)" % colour_type)
    if len(data) < 1024:
        problems.append("data/logo.png is %d bytes, which cannot hold the mark" % len(data))


def check_session():
    path = os.path.join(ROOT, "data", "sakhr-session")
    if not os.path.isfile(path):
        problems.append("missing data/sakhr-session")
        return
    if not os.access(path, os.X_OK):
        problems.append("data/sakhr-session is not executable")
    text = open(path, encoding="utf-8").read()
    for fragment in ("session/labwc", "openbox-rc.xml"):
        if fragment not in text:
            problems.append("sakhr-session does not use %s" % fragment)


def main():
    check_theme()
    check_masks()
    check_xml()
    check_session()
    check_logo()
    if problems:
        for problem in problems:
            print("FAIL: %s" % problem)
        return 1
    print("theme, masks, session config: all structurally sound")
    return 0


if __name__ == "__main__":
    sys.exit(main())
