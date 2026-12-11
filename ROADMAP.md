<div align="right">

# خطة التنفيذ — أربع أسابيع

**Sakhr — four-week execution plan**

11 ديسمبر 2026 → 10 يناير 2027 · الفرع: `plan/roadmap`

</div>

---

<div align="right">

## ١. الأربع أسابيع دي بتعمل إيه

الخطة في [PLAN.md](PLAN.md) بتقول إيه اللي هنبنيه. الملف ده بيقول إيه اللي بيطلع كل أسبوع، وفين بيعيش في المستودع، وإزاي أي حد من بره يتأكد إنه اشتغل.

الهدف مش نخلّص تكافؤ ويندوز في أربع أسابيع، ده مستحيل. الهدف إن المشروع يبقى في وضع منظم: جذر واحد (main) بيتبني على musl وglibc، حزمة تتركب، قياس مكتوب، واختصارات مسجّلة في اختبار بيتشغل لوحده. من أول أسبوع الشغل بيبان، ومن أول أسبوع أي حد يقدر يشغّل الاختبارات.

**حالة البداية:** الأساس بتاع الواجهة موجود بالفعل على فرع `work/shell-skeleton` (C++ وQt6 Widgets، `src/core` و`src/panel` و`src/startmenu` و`src/quicksettings` و`src/desktop`، وثيم النوافذ في `data/themes/Sakhr`، وسكربت الجلسة `data/sakhr-session`، وCI في `.github/workflows/build.yml`). ومشغّل التطبيقات جاهز كمان في `src/core/launcher.cpp` ومختبَر في الـ CI: بيقرا `Exec`، ويشيل أكواد الحقول، وبيحافظ على الوسائط اللي بين علامات تنصيص، وبيلفّ `Terminal=true` في طرفية الجلسة، وبيشغّل detached، ومربوط بقائمة ابدأ وأيقونات سطح المكتب. المسارات اللي تحت هي مكانها بعد ما الفرع ده ينزل على `main` في الأسبوع الأول.

## ٢. الأسابيع

### الأسبوع ١ — 14–20 ديسمبر: الجذر والحزمة والقياس

**اللي بيطلع:** الأساس من `work/shell-skeleton` بينزل على `main` بعد ما الـ CI يبقى أخضر، ووظيفة CI تانية على `alpine:3.25` (musl) جنب اللي على `ubuntu-24.04` (glibc)، وأول حزمة `apk` من `packaging/apk/APKBUILD` فيها سكربت الجلسة، وأداة القياس `tools/measure.sh`، وقائمة جولة الشكل `docs/walkthrough.md` فاضية ومستنية الصور.

**فين:** `.github/workflows/build.yml` · `packaging/apk/` · `tools/measure.sh` · `docs/walkthrough.md`

**اختبار أي حد يشغّله:** على Alpine 3.25 نظيفة، `apk add --allow-untrusted sakhr-shell-*.apk && sakhr-shell --version` بيطبع رقم الإصدار، و`QT_QPA_PLATFORM=offscreen sakhr-shell --screenshot /tmp/shot.png --size 1024x768` بيكتب PNG مقاسه 1024×768 (والبرنامج بيقبل `SAKHR_OFFSCREEN=1` كاختصار لنفس الحاجة). و`tools/measure.sh` بيطبع سطرين: `shell_rss_mb=` و`first_paint_ms=`، وبيخرج بصفر.

### الأسبوع ٢ — 21–27 ديسمبر: الاختصارات اللي في إيدنا، والكومبوزيتور

**اللي بيطلع:** سلوك زرار ويندوز على الضغط نفسه (يفتح، وبضغطة تانية يقفل، ويلغي لو جه معاه حرف)، وWin+E وWin+S وWin+I وWin+A وWin+X وWin+1..9 وWin+L، وتبديل اللغة على Alt+Shift وCtrl+Shift وWin+Space، وربط Alt+Tab وAlt+F4 وWin+الأسهم وWin+D في `data/labwc/rc.xml` و`data/openbox/rc.xml`، وأداة `tools/keys-probe.sh` بتطبع جدول الحالة، والجدول الحيّ في `docs/shortcuts.md` بعمود حالة جنب كل اختصار.

**فين:** `src/core/superkeygrab.cpp` · `src/core/shellipc.cpp` · `data/labwc/` · `data/openbox/` · `tools/keys-probe.sh` · `docs/shortcuts.md`

**اختبار أي حد يشغّله:** `tools/keys-probe.sh` بيطبع 20 صف وبيخرج بصفر بس لما كلهم PASS، وبيعرض مدة فتح القائمة (المتوسط لازم أقل من 50 مللي). ولقطة للجدول في `docs/screenshots/`.

### الأسبوع ٣ — 28 ديسمبر – 3 يناير: مدير الملفات، إقفال الفجوات

**حالة البداية:** الشريحة الأولى خلصت قبل ميعادها على فرع `work/fm-slice` (كوميت `fcef4c43`): الـ workflow-ين في الـ CI أخضرين، والـ `selftest` فيه 31 فحص بيشتغل بضغطات مفاتيح حقيقية، وأربع لقطات في `docs/screenshots/fm-01..04`. اللي ناقص وبيتشتغل عليه دلوقتي: التبويبات، والسحب والإفلات على مجلدات فرعية، والأقراص والوسائط الحقيقية وتركيبها، ومدخلات قائمة الكليك يمين اللي بتيجي من المحرك.

**اللي بيطلع:** `sakhr-filemanager` في `src/apps/filemanager/` (فوق `libfm-qt`، ومعتمد على `sakhr_core` بس ومش على البانل)، وفيه سايدبار، **وخانة مسار بتتكتب بالإيد زي الرسمة (مش breadcrumb)**، والتبويبات، والسحب والإفلات على مجلد فرعي، والأقراص والتركيب، وقائمة الكليك يمين، وبيتفتح من Win+E ومن أيقونة سطح المكتب.

**فين:** `src/apps/filemanager/` · `.github/workflows/filemanager.yml` · `CMakeLists.txt` · `packaging/apk/APKBUILD` (تبعية `libfm-qt`)

**اختبار أي حد يشغّله:** `sakhr-filemanager --selftest /tmp/fm-check` بيشغّل الـ31 فحص ويطبع النتيجة ويخرج بصفر، و`tools/filemanager-frames.sh` بيطلع أربع صور 1024×768 في `docs/screenshots/`.

### الأسبوع ٤ — 4–10 يناير: الإعدادات، «عن صخر»، وجولة الشكل، وكشف النضج

**اللي بيطلع:** `sakhr-settings` في `src/apps/settings/` بترتيب أبواب ويندوز، تلات أبواب شغالة (التخصيص، النظام، الوقت واللغة) والباقي معروض ومكتوب عليه «مش في النسخة الأولى» من غير لينكات ميتة؛ نافذة «عن صخر» بتقول إنها مبنية على Qt و`libfm-qt` والتوزيعة؛ جولة الشكل متصوّرة بالكامل في `docs/walkthrough.md`؛ وكشف النضج `docs/MATURITY.md` بستة صفوف وأرقام.

**فين:** `src/apps/settings/` · `docs/walkthrough.md` · `docs/MATURITY.md` · `tools/walkthrough.sh`

**اختبار أي حد يشغّله:** `tools/walkthrough.sh` بيطلع 6 صور `docs/screenshots/walkthrough-0N.png` وبيخرج بصفر، و`grep -ri lxqt src/ data/ packaging/` بيرجع صفر سطر في الملفات اللي بتتشحن، وجدول `docs/MATURITY.md` فيه 6 صفوف كل واحد فيهم رقم أو PASS.

## ٣. «ناضج» يعني إيه

ده الحد اللي نسخة Home مستنياها. مش رأي، ستة شروط كل واحد بيتقاس:

| الشرط | إيه اللي بيتقاس | الحد |
| --- | --- | --- |
| تكافؤ اختصارات ويندوز ١٠ | الجدول الحيّ في `docs/shortcuts.md` (بيتعمل في الأسبوع ٢ بعمود حالة)، و`tools/keys-probe.sh` هو اللي بيقرر كل صف؛ والمواصفة نفسها في القسم ٥ من [PLAN.md](PLAN.md) | كل صف في الجدول حالته PASS، وأي صف بيفشل في الـ probe معناه الشرط أحمر، وصفر اختصار مربوط بصفر |
| تكافؤ الإعدادات | الأبواب الـ11 بترتيب ويندوز موجودة، وكل باب إما شغال أو مكتوب عليه «مش في النسخة الأولى» | 11/11 موجود، صفر لينك ميت، وصفر صفحة فاضية |
| مفيش أثر LXQt أو openbox | جولة `docs/walkthrough.md`: شريط النافذة، الأشرطة العلوية، السايدبار، التبويبات، الإعدادات، «عن صخر»، القوائم، المؤشر | كل سطح متصوّر، صفر شعار، صفر ثيم أيقونات افتراضي، صفر حوار جاي من بره التصميم |
| عربي وRTL في كل حاجة | نفس الجولة، زايد فحص النصوص: كل نص ظاهر مترجم، ومفيش نص مقصوص عند 1024×768 | صفر نص إنجليزي جاي من upstream، صفر نص مقصوص |
| رسوماته وشريط التلات نقط زي الرسمة | مقارنة جنب لجنب مع `design/concept-02-marked-up.jpg` لأربع شاشات: سطح المكتب، القائمة، الإعدادات السريعة، نافذة الملفات | الشريط فيه التلات نقط في نفس المكان، والنخلة وأيقونات العمود زي الرسمة، والموافقة مكتوبة في `docs/MATURITY.md` |
| بيشتغل على بنتيوم 4 بـ 1.25 جيجا | أرقام البوابة من القسم ٢ في الخطة، على VM برام 1.25 جيجا مع `labwc`، ومرة على الجهاز نفسه | الواجهة ≤150 ميجا، البانل يظهر ≤4 ثواني، الجلسة مع متصفح ≤900 ميجا |

لحد ما الستة يبقوا خضر، نسخة Home بتفضل على واجهتها الحالية. ولما يبقوا خضر، اللي بيطلع **نسخة Home كاملة مش beta**: ISO فيها صخر كجلسة افتراضية، الـ11 باب شغالين، والصور والأرقام مرفقة مع ملاحظات الإصدار، ومفيش كلمة beta في العنوان.

## ٤. اللي الأربع أسابيع دي مش بتعمله

- مش بتخلّص الإعدادات: 3 أبواب من 11، والباقي معروض ومعلّم.
- مش بتعمل شبكة الملفات (SMB/NFS/SSH)، ولا معاينة فيديو، ولا تقسيم النافذة.
- مش بتطلع نسخة Home، ولا ISO جديد.
- مش بتغطي deb وrpm وPKGBUILD؛ الأربع أسابيع على apk بس.
- مش بتلمس مضمون [PLAN.md](PLAN.md)؛ ده طبقة تنفيذ فوقه.

</div>

---

# Sakhr — four-week execution plan

11 December 2026 → 10 January 2027 · branch `plan/roadmap`

## 1. What these four weeks are for

[PLAN.md](PLAN.md) says what gets built. This file says what ships each week, where it lives in the repository, and how a stranger can check that it works.

The goal is not to finish Windows parity in four weeks, which is impossible. The goal is to put the project in order: one trunk that builds on musl and glibc, a package that installs, a written measurement, and shortcuts covered by a test anyone can run. From week one the work is visible, and from week one anyone can run the checks.

**Starting point:** the shell skeleton already exists on `work/shell-skeleton` (C++ and Qt6 Widgets: `src/core`, `src/panel`, `src/startmenu`, `src/quicksettings`, `src/desktop`, the window theme in `data/themes/Sakhr`, the session script `data/sakhr-session`, and CI in `.github/workflows/build.yml`). The app launcher is already there and green in CI, in `src/core/launcher.cpp`: it parses `Exec`, strips field codes, keeps quoted arguments intact, wraps `Terminal=true` in the session terminal, starts detached, and is wired to the start menu and the desktop icons. The paths below are where things sit once that branch lands on `main` in week 1.

## 2. The weeks

### Week 1 — 14-20 December: trunk, package, measurement

**Ships:** the skeleton from `work/shell-skeleton` lands on `main` behind a green CI; a second CI job on `alpine:3.25` (musl) beside the `ubuntu-24.04` (glibc) one; the first `apk` from `packaging/apk/APKBUILD` carrying the session script; `tools/measure.sh`; and the empty walkthrough checklist `docs/walkthrough.md` waiting for its screenshots.

**Where:** `.github/workflows/build.yml` · `packaging/apk/` · `tools/measure.sh` · `docs/walkthrough.md`

**Stranger test:** on a clean Alpine 3.25, `apk add --allow-untrusted sakhr-shell-*.apk && sakhr-shell --version` prints the version, and `QT_QPA_PLATFORM=offscreen sakhr-shell --screenshot /tmp/shot.png --size 1024x768` writes a 1024×768 PNG (the binary also honours `SAKHR_OFFSCREEN=1` as a shortcut for the same thing). `tools/measure.sh` prints `shell_rss_mb=` and `first_paint_ms=` and exits 0.

### Week 2 — 21-27 December: the shortcuts we own, and the compositor

**Ships:** the Windows key acting on the press itself (opens, second press closes, a combo cancels it); Win+E, Win+S, Win+I, Win+A, Win+X, Win+1..9 and Win+L; language switching on Alt+Shift, Ctrl+Shift and Win+Space; Alt+Tab, Alt+F4, Win+arrows and Win+D bound in `data/labwc/rc.xml` and `data/openbox/rc.xml`; `tools/keys-probe.sh` printing the state table; and the living table in `docs/shortcuts.md` with a status column beside every shortcut.

**Where:** `src/core/superkeygrab.cpp` · `src/core/shellipc.cpp` · `data/labwc/` · `data/openbox/` · `tools/keys-probe.sh` · `docs/shortcuts.md`

**Stranger test:** `tools/keys-probe.sh` prints 20 rows and exits 0 only when every row is PASS, and reports menu-open latency (median under 50 ms). A screenshot of the table goes to `docs/screenshots/`.

### Week 3 — 28 December - 3 January: the file manager, closing the gaps

**Starting point:** the first slice landed ahead of schedule on `work/fm-slice` (commit `fcef4c43`): both CI workflows are green, the `selftest` runs 31 checks with real key presses, and four frames sit in `docs/screenshots/fm-01..04`. Still open and being worked now: tabs, drag and drop onto subfolders, real volumes and mounting, and the engine's context-menu entries.

**Ships:** `sakhr-filemanager` in `src/apps/filemanager/` (on `libfm-qt`, depending on `sakhr_core` only, never on the panel), with a sidebar, **a typeable path field as the concept draws it, not a breadcrumb trail**, tabs, drag and drop onto a subfolder, volumes and mounting, the context menu, and opening from Win+E and from the desktop icon.

**Where:** `src/apps/filemanager/` · `.github/workflows/filemanager.yml` · `CMakeLists.txt` · `packaging/apk/APKBUILD` (the `libfm-qt` dependency)

**Stranger test:** `sakhr-filemanager --selftest /tmp/fm-check` runs the 31 checks, prints the result and exits 0, and `tools/filemanager-frames.sh` writes four 1024×768 frames into `docs/screenshots/`.

### Week 4 — 4-10 January: Settings, About, the walkthrough, the maturity scorecard

**Ships:** `sakhr-settings` in `src/apps/settings/` in Windows' category order with three pages live (Personalisation, System, Time and Language) and the rest listed and marked "not in v1" with no dead links; an About box that names Qt, `libfm-qt` and the distro; the full re-skin walkthrough screenshotted in `docs/walkthrough.md`; and `docs/MATURITY.md` with six rows and numbers.

**Where:** `src/apps/settings/` · `docs/walkthrough.md` · `docs/MATURITY.md` · `tools/walkthrough.sh`

**Stranger test:** `tools/walkthrough.sh` writes six screenshots `docs/screenshots/walkthrough-0N.png` and exits 0; `grep -ri lxqt src/ data/ packaging/` returns zero lines in shipped files; and every row of `docs/MATURITY.md` carries a number or a PASS.

## 3. What "mature" means

This is the bar the Home edition waits for. Not an opinion: six conditions, each measured.

| Condition | What is measured | The bar |
| --- | --- | --- |
| Windows 10 shortcut parity | the living table in `docs/shortcuts.md` (created in week 2 with a status column), with `tools/keys-probe.sh` deciding each row; the specification itself is section 5 of [PLAN.md](PLAN.md) | every row PASS, any row the probe fails turns the bar red, and zero unbound shortcuts |
| Settings parity | the eleven categories exist in Windows' order, and each is either live or marked "not in v1" | 11/11 present, zero dead links, zero blank pages |
| No recognisable LXQt or openbox chrome | the `docs/walkthrough.md` tour: window chrome, toolbars, sidebar, tabs, settings pages, About box, menus, cursor | every surface screenshotted, zero logos, zero default icon theme, zero dialog that came from outside the design |
| Arabic and RTL everywhere | the same tour plus a string check: every visible string translated, nothing clipped at 1024×768 | zero upstream English strings, zero clipped strings |
| His artwork and the three-dot title bars as drawn | side-by-side with `design/concept-02-marked-up.jpg` for four screens: desktop, menu, quick settings, file window | three dots where the drawing has them, the palm and the icon column as drawn, approval recorded in `docs/MATURITY.md` |
| Runs on a Pentium 4 with 1.25 GB | the plan's section 2 gate numbers on a 1.25 GB VM with `labwc`, and once on the machine itself | shell ≤150 MB, panel visible ≤4 s, session with a browser ≤900 MB |

Until all six are green, the Home edition keeps its current interface. When they are green, what ships is a **complete Home release, not a beta**: an ISO with Sakhr as the default session, all eleven Settings categories live, the screenshots and numbers attached to the release notes, and no "beta" in the title.

## 4. What these four weeks do not do

- Not all of Settings: 3 pages of 11, the rest listed and marked.
- No network shares (SMB/NFS/SSH), no video preview, no split view.
- No Home release and no new ISO.
- No deb, rpm or PKGBUILD; these four weeks are apk only.
- No change to the substance of [PLAN.md](PLAN.md); this is the execution layer on top of it.
