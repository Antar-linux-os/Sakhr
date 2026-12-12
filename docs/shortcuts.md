# الاختصارات — الجدول متولّد من الإعداد

**الملف ده متولّد، متعدّلوش بإيدك.** `tools/gen-shortcuts.py` بيقراه من الملفات اللي
بتحدد الإجابة: الجدول من `src/core/shortcuts.cpp`، ومين بيملك المفتاح من
`data/openbox/rc.xml` و`data/labwc/rc.xml` و`src/main.cpp`، وخيارات الكيبورد من
`data/xkb-options`، والتحقق من `tools/keys-probe.sh`. الـ CI بيعيد توليده ويفشل لو
الملف اتغيّر، فالسطر اللي هنا هو اللي الإعداد بيعمله فعلاً.

الأعمدة أربعة: الاختصار، ومين بيملكه، وحالته، والبروب بيتأكد من إيه بكلامه هو.

| الاختصار | مين بيملكه | الحالة | البروب بيتأكد من إيه |
| --- | --- | --- | --- |
| Win | صخر على X11 (grab)، الكومبوزيتور على Wayland | مربوط | `win` — menu opened ($NOW) |
| Win+E | صخر | مربوط | `win-e` — dispatched ($cmd) |
| Win+D | الكومبوزيتور (openbox وlabwc) | مربوط | `win-d` — _NET_SHOWING_DESKTOP=1 |
| Win+L | صخر | مربوط | `win-l` — dispatched ($cmd) |
| Win+S | صخر | مربوط | `win-s` — search focused |
| Win+I | صخر | مربوط | `win-i` — dispatched ($cmd) |
| Win+A | صخر | مربوط | `win-a` — quick settings opened ($AFTER_Q) |
| Win+X | صخر | مربوط | `win-x` — dispatched ($cmd) |
| Win+1..9 | صخر | مربوط | `win-1..9` — all nine dispatched |
| Win+arrows | الكومبوزيتور (openbox وlabwc) | مربوط | `win-arrows` — left $LEFT, right $RIGHT, up $UP, down $DOWN |
| Alt+Tab | الكومبوزيتور (openbox وlabwc) | مربوط | `alt-tab` — focus moved |
| Win+Tab | مفيش | مش في النسخة الأولى | `win-tab` — no equivalent in this release (PLAN.md section 5) |
| Win+Shift+S | مفيش | مش في النسخة الأولى | `win-shift-s` — no equivalent in this release; named here so it is not silently missing |
| Win+V | مفيش | مش في النسخة الأولى | `win-v` — no equivalent in this release; named here so it is not silently missing |
| Win+P | مفيش | مش في النسخة الأولى | `win-p` — no equivalent in this release; named here so it is not silently missing |
| Alt+F4 | الكومبوزيتور (openbox وlabwc) | مربوط | `alt-f4` — window closed ($BEFORE_X -> $AFTER_X) |
| Ctrl+Shift+Esc | صخر | مربوط | `ctrl-shift-esc` — dispatched ($cmd) |
| PrintScreen | صخر | مربوط | `print` — dispatched ($cmd) |
| Alt+Shift | XKB في الجلسة (`grp:alt_shift_toggle`) | مربوط | `lang-alt-shift` — XKB option $opt is active |
| Ctrl+Shift | XKB في الجلسة (`grp:ctrl_shift_toggle`) | مربوط | `lang-ctrl-shift` — XKB option $opt is active |
| Win+Space | صخر | مربوط | `lang-win-space` — layout $BEFORE_L -> $AFTER_L |
| Ctrl+C / X / V / A / Z | التطبيق | على التطبيق | `app-clipboard` — belongs to the application; sakhr-files arrives in week 3 |
| Delete | التطبيق | على التطبيق | `app-delete` — belongs to the application; sakhr-files arrives in week 3 |
| Shift+Delete | التطبيق | على التطبيق | `app-shift-delete` — belongs to the application; sakhr-files arrives in week 3 |
| F2 | التطبيق | على التطبيق | `app-rename` — belongs to the application; sakhr-files arrives in week 3 |
| Ctrl+Shift+N | التطبيق | على التطبيق | `app-new-folder` — belongs to the application; sakhr-files arrives in week 3 |
| Alt+Enter | التطبيق | على التطبيق | `app-properties` — belongs to the application; sakhr-files arrives in week 3 |
| F5 | التطبيق | على التطبيق | `app-refresh` — belongs to the application; sakhr-files arrives in week 3 |
| Ctrl+F | التطبيق | على التطبيق | `app-find` — belongs to the application; sakhr-files arrives in week 3 |

## الحصيلة

الصفوف: 29 — مربوط: 12، الأمر بيتنفّذ والتطبيق مش مبني: 5، على التطبيق: 8، مش في النسخة الأولى: 4.

مفيش صف مربوط على كومبوزيتور ومش مربوط على التاني.
