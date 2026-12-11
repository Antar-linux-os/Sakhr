# قياس صخر — بانل تجريبي بـ Qt6 Widgets

**Sakhr measurement gate — Qt6 Widgets panel prototype**

11 ديسمبر 2026 · 11 December 2026 · فرع العمل: `work/measure-panel` (لم يُدمج، لم يُنشر إصدار، `PLAN.md` لم يُمَس)

---

## الخلاصة بالعربي

القياس عدّى الحدود الأربعة، لكنه اتعمل على بيئة بديلة، مش على VM برام 1.25 جيجا زي ما الخطة طلبت. الجهاز اللي قاس عليه نواة واحدة فعلاً، لكن المعالج أحدث بكتير من بنتيوم 4، والرام 2 جيجا مش 1.25، ومفيش Wayland ولا `labwc` (القياس على X11 بـ Xvfb). عشان كده الأرقام دي مؤشر قوي، مش البوابة النهائية: البوابة لسه محتاجة VM بـ 1.25 جيجا و`labwc`، وبعدها الجهاز الحقيقي.

| البوابة | الحد | المقيس | النتيجة |
| --- | --- | --- | --- |
| ذاكرة الواجهة | ≤ 150 ميجا | 58.1 ميجا PSS (65.9 RSS) واقفة، و62.1/70.2 بعد استخدام القوائم | عدّت |
| ظهور البانل بعد بداية الجلسة | ≤ 4 ثواني | 0.125 ثانية (0.122–0.138، 5 مرات) من تشغيل العملية لحد أول رسم | عدّت، بس مش محسوب فيها وقت الكومبوزيتور |
| الجلسة كلها والمتصفح مفتوح | ≤ 900 ميجا | 647 ميجا PSS (البانل 63.9 + سيرفر الرسم 71.6 + فايرفوكس 511.4)، وفي تشغيل تاني 577 ميجا | عدّت |
| فتح قائمة ابدأ | 100–200 مللي | 5.1 مللي (4.3–10.2) من الضغطة لحد أول رسم | عدّت بفارق كبير |

**جملة واحدة:** Qt6 Widgets تستحمل الجهاز الضعيف على القياس ده — الواجهة لوحدها بتاخد أقل من نص حدها، والقائمة بتفتح في 5 مللي، والجلسة كلها مع متصفح تقيل 647 ميجا من 900.

اللي لسه محتاج تأكيد: وقت الإقلاع لحد ظهور البانل مع الكومبوزيتور (`labwc`) على VM برام 1.25 جيجا، والرقم ده على بنتيوم 4 نفسه. الرقم الوحيد اللي ممكن يقلب النتيجة هو الجلسة مع المتصفح، لأن 511 ميجا منها متصفح فايرفوكس ESR على أوبونتو، مش المتصفح الخفيف اللي هيتشحن في النسخة الخفيفة.

---

## English: what was measured, on what

### The prototype

A throwaway Qt6 Widgets panel (`sakhr_panel.py`, ~600 lines, Python + PyQt6), not production code: bottom panel with the Arabic clock and date, the right-hand icon column with the six labels from the concept, a start menu with a working search and "كل التطبيقات", a quick-settings popup with the effects switch and the transparency slider, grey palette, RTL throughout, weak-device defaults (effects off). It measures itself and writes `metrics.json`; a control socket lets the harness open the menu and fill the search box.

Qt 6.12.0 (PyQt6 6.12.1 wheels) — the same Qt series as Alpine v3.25's `qt6-qtbase` 6.12.1.

### The environment, and how it differs from the gate

| | Gate asks for | What I measured on |
| --- | --- | --- |
| CPU | one core | one vCPU, Intel Xeon Platinum 8175M @ 2.5 GHz |
| RAM | 1.25 GB | 2 GB (not constrained) |
| Display stack | Wayland + `labwc` + layer-shell | X11 + Xvfb 1024x768x24, software raster |
| Build | C++ Qt6 | Python + PyQt6 (includes the CPython runtime in its RSS) |
| Browser | the Light edition's browser | Firefox ESR 140 on Ubuntu 22.04 |

No virtualisation was available in my environment (no KVM, no root), so an Alpine VM at 1.25 GB could not be booted. Every number below is real, measured, and produced by a real running panel — but on the machine above, not on the gate's machine.

### Results

| Gate | Limit | Measured | Verdict |
| --- | --- | --- | --- |
| Shell RAM (idle, panel only) | ≤ 150 MB | **58.1 MB PSS**, 65.9 MB RSS; 62.1 / 70.2 MB after the menus had been used | pass |
| Session start → panel visible | ≤ 4 s | **0.125 s** median (0.122–0.138 s over 5 cold starts), process start → first paint; the panel's own internal timer reads 0.113 s | pass, but excludes compositor start |
| Whole session, browser open | ≤ 900 MB | **647 MB PSS** = panel 63.9 + X server 71.6 + Firefox family 511.4; a second, shorter browser session measured 577 MB (panel 57.0 + X 67.4 + Firefox 452.1) | pass |
| Start menu open | 100–200 ms | **5.1 ms** median (4.3–10.2 ms over 12 real clicks), click → first paint; first open of a session 10.2 ms | pass, far inside |

Method notes:

- **RAM** is reported as PSS (proportional set size) summed over the process tree, because summing RSS across processes double counts shared pages. The raw RSS sum for the same session is 1.15 GB and is misleading.
- **Session total** is the panel plus the display server plus every Firefox process. 79% of it is the browser; the shell's share is 10%.
- **Panel visible** is process start to the panel's first paint. The real gate number also includes `labwc` and the login-to-session step, which this environment cannot measure.
- **Menu latency** is the click event to the menu's first paint inside the process, so it excludes the X flush and the drop-shadow pass. Even if the P4 is ten times slower here, the number stays inside the budget.
- The prototype is Python. A C++ build would carry no CPython runtime, so the shell figure here overstates the real one — the RAM result is conservative in the right direction.

### Does Qt6 Widgets hold?

Yes on this proxy: 58–62 MB of shell against a 150 MB limit, a 5 ms menu against a 100–200 ms budget, 647 MB for the whole session with a heavy browser against 900 MB, and a panel that paints 0.13 s after the process starts. The remaining risk is concentrated in two places the gate still has to see: the compositor's own cost at boot on a 1.25 GB VM, and whether a real Pentium 4 multiplies these latencies by enough to matter (it has ~10x headroom before the menu limit is threatened).

### Files

- `sakhr_panel.py` — the prototype (Qt6 Widgets, RTL, grey palette, self-measuring)
- `final_measure2.sh`, `run_session.sh`, `ctl.py` — the measurement harness
- `page.html` — the local Arabic page used for the browser session
- `shot-01-desktop.png` … `shot-06-quick-crop.png` — the screenshots of the running panel

**ملاحظة:** الصور في `measure/screenshots/` جنب التقرير ده، وسكربتات القياس (`run_session.sh`، `ctl.py`، `page.html`) مش محفوظة. / Note: the screenshots are archived beside this report in `measure/screenshots/`; the harness scripts (`run_session.sh`, `ctl.py`, `page.html`) were not preserved.
