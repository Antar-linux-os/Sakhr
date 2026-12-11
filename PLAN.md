<div align="right">

# خطة صخر — النسخة الأولى

**Sakhr — the interface plan, version 1**

</div>

---

<div align="right">

## ١. صخر إيه بالظبط

صخر هو الواجهة: الشريط (البانل)، قائمة ابدأ، أيقونات سطح المكتب، مركز الإشعارات، الإعدادات السريعة (الصوت والشبكة)، وبرنامج الإعدادات بتاعه. **مش توزيعة، ومش مدير نوافذ.**

بيشتغل فوق التوزيعة: هو بيرسم سطح المكتب بس، ومدير النوافذ بتاع التوزيعة هو اللي بيفتح النوافذ ويقفلها ويحركها. على Wayland بنشتغل تحت `labwc`، وعلى X11 تحت `openbox`. عشان كده نفس الحزمة تتركّب على عنتر وألباين ودبيان وأوبونتو وفيدورا وآرش من غير ما تلمس النظام نفسه، والتوزيعة تفضل هي اللي بتدير الحزم والتحديثات.

مدير الملفات الافتراضي هو **دولفين** (Dolphin)، مش تطبيق ملفات عام. تفاصيله وحساب وزنه في القسم ٤.

**الشكل** (الصورتين في `design/`): النسخة المعلّمة هي الأساس. بانل رفيع في نص الشاشة تحت، أيقونات سطح المكتب على اليمين، ساعة وتاريخ عربي، قائمة ابدأ فيها بحث، ورمادي هادي بزوايا مدوّرة. عربي الأول، اتجاه RTL من أول عنصر لآخر عنصر، والإحساس قريب من ويندوز من غير ما نقلّده حرف بحرف.

## ٢. الحزمة التقنية، وليه

قارنّا تلات طرق:

| الطريقة | إيه هي | الذاكرة (تقدير) | المشكلة |
| --- | --- | --- | --- |
| **Qt6 Widgets + Wayland** | البانل والقوائم بـ Qt Widgets، والواجهة بتشتغل layer-shell تحت labwc | 100–160 ميجا للواجهة + 25–40 للكومبوزيتور | الرسم على المعالج، فالمؤثرات الثقيلة مش واردة |
| Qt6 Quick / QML | نفس الفكرة بس الواجهة بـ QML | 200–300 ميجا | QML عايز OpenGL، وكارت SiS 330 ملوش درايفر شغال، فهيقع على رسم برمجي وياكل المعالج |
| C على wlroots مباشرة | بانل صغير من غير أي toolkit | 15–30 ميجا | كل حاجة من الصفر: تشكيل النص العربي والـ bidi والقوائم والإعدادات، ده شغل سنين |

**التوصية: Qt6 Widgets + Wayland.** الأسباب: نفس الكود على كل توزيعة فيها Qt6، والنص العربي والـ RTL شغالين جاهزين من Qt، والرسم على المعالج مش محتاج كارت شاشة سليم، وده بالظبط وضع الجهاز القديم. الـ QML بنسيبه للمؤثرات الاختيارية في نسخة Home بس، وبعد ما يتقاس إنه مش بيبطّأ الجهاز.

اللي رفضناه من الأول: Electron وأي محرك ويب جوه الواجهة (مئات الميجا على جهاز بـ 1.25 جيجا)، وكمان بناء كومبوزيتور خاص بينا من الأول.

### التكلفة على بنتيوم 4

- **ديسك:** اللي الواجهة محتاجاه من Qt6 حوالي 22 ميجا مركّبة: `qt6-qtbase` 17.4 + `qt6-qtwayland` 3.5 + `qt6-qtsvg` 0.9 + `qt6-qtimageformats` 0.6 (أرقام APKINDEX بتاع ألباين v3.25، تحت في المصادر).
- **رام:** تقدير 100–160 ميجا للواجهة و25–40 للكومبوزيتور، يعني سطح مكتب كامل في حدود 200–250 ميجا قبل أي برنامج. ده تقدير مش قياس، والقياس هو أول حاجة في الخطة.
- **معالج:** Qt Widgets بيرسم على المعالج، ففتح قائمة على P4 3 جيجا هرتز تقريباً 100–200 مللي، وإعادة رسم البانل مساحة صغيرة فمش حاسّة.
- **الشفافية:** على جهاز ملوش OpenGL الكومبوزيتور بيشتغل بـ `WLR_RENDERER=pixman` (رسم برمجي). ده كويس لشريط رفيع، ووحش لشاشة كاملة بتتحرك.
- **البديل الأخف لو القياس طلع وحش:** نفس الشكل مبني على `lxqt-panel` (3.8 ميجا مركّبة) بدل واجهة كاملة من عندنا، للنسخة الخفيفة بس.

### بوابة القياس قبل أي كود

أسبوع واحد: بانل تجريبي بـ Qt6 على VM برام 1.25 جيجا، وعلى جهاز P4 نفسه. الحدود: الواجهة ≤ 150 ميجا رام، والإقلاع لحد ما البانل يظهر ≤ 4 ثواني، والذاكرة كلها بعد فتح المتصفح ≤ 900 ميجا. لو عدّت، نكمل على Qt6 Widgets. لو لأ، النسخة الخفيفة تفضل LXQt + شكل صخر، والنسخة الكاملة تاخد Qt6.

## ٣. بيركب على إيه وإزاي

| التوزيعة | libc | Qt6 اللي فيها | الحزمة |
| --- | --- | --- | --- |
| AntarLinuxOS 1.x (Alpine 3.25) | musl | qt6-qtbase 6.12.1 | apk |
| Alpine 3.25 | musl | qt6-qtbase 6.12.1 | apk |
| دبيان 13 (trixie) | glibc | qt6-base 6.8.2 | deb |
| أوبونتو 24.04 LTS | glibc | qt6-base 6.4.2 (universe) | deb |
| أوبونتو 25.10 | glibc | qt6-base 6.9.2 | deb |
| فيدورا 43 | glibc | qt6-qtbase 6.10.3 | rpm |
| آرش | glibc | qt6-base 6.12.1 | PKGBUILD |

- **بناءين، مش واحد:** واحد على musl (عنتر وألباين) وواحد على glibc (الباقي). مفيش Qt متجمّع جوه الحزمة؛ كل بناء بياخد Qt بتاع التوزيعة، عشان الأمان والتحديثات تفضل مسؤولية التوزيعة.
- **أرضية Qt:** 6.5. يعني أوبونتو 24.04 (6.4.2) تحت الأرضية، فهتشتغل في وضع X11 (بانل تحت openbox) لحد ما نتأكد منها في مرحلة التغليف، أو نبني ليها Qt بنفسنا. 25.10 فوق الأرضية عادي.
- **اللي لازم يكون موجود في كل توزيعة:** Qt6 Core/Gui/Widgets/DBus، `qt6-qtwayland`، `wayland` و`wayland-protocols`، `layer-shell-qt`، خط عربي (`font-noto-naskh-arabic`)، `fontconfig` و`harfbuzz`، أيقونات، وكومبوزيتور بيدعم `wlr-layer-shell` (`labwc` أو `sway` أو KWin).
- **في ألباين بالتحديد:** Qt6 كله في مستودع **community** مش main، فلازم يكون مفتوح في الـ ISO. `layer-shell-qt` 6.8.4 و`labwc` 0.20.3 موجودين في community برضه.
- **التغليف:** `apk` لعنتر وألباين الأول (بعدين محاولة في community)، `deb` لدبيان 13 وأوبونتو، `rpm` لفيدورا 43+، `PKGBUILD` لآرش، وتار سورس + CMake لأي حد تاني. مفيش Flatpak ولا AppImage ولا سناب في النسخة الأولى.
- **جلسة التشغيل:** سكربت `sakhr-session` بيشغّل الكومبوزيتور + الواجهة، وبيتحط في قائمة الجلسات (`wayland-sessions`) عشان يظهر في شاشة الدخول.

## ٤. مدير الملفات: دولفين

مدير الملفات الافتراضي في صخر هو **دولفين**، زي اللي في الموكاب المعلّم، ومش تطبيق ملفات عام.

دولفين من نفس عائلة Qt (KDE Frameworks)، فمش بيدخّل حزمة تانية غريبة، بس بيجرّ معاه مكتبات KDE. أرقام ألباين v3.25 على x86:

- `dolphin` نفسه: 3.1 ميجا مركّبة.
- مع كل اللي بيعتمد عليه: 124 حزمة، 90 ميجا (من غير `mesa` و`llvm`).
- مقارنة بمدير ملفات Qt خفيف زي `pcmanfm-qt`: 38 حزمة، 20 ميجا. يعني دولفين بيزوّد حوالي **94 حزمة و73 ميجا**، وأتقل حاجة فيها `samba-libs` (21.2 ميجا) عشان تصفّح الشبكة، ومعاها `kio-extras` و`qt6-qtmultimedia` و`udisks2`.
- على آرتش الحزمة نفسها 16.3 ميجا مركّبة، وفي دبيان 13 الاسم `dolphin` برضه.

على جهاز ضعيف: دولفين بياكل تقديرياً 60–120 ميجا رام وهو فاتح مجلد، ووقت فتحه على P4 تقريباً 2–4 ثواني، يعني هو أتقل تطبيق في الطقم الافتراضي.

عشان يفضل مستعمل: مش بنحمّله مع الدخول، بنقفل فهرسة Baloo (`baloo-libs` بتيجي معاه)، وبنقفل الصور المصغّرة والمعاينات في إعدادات الـ ISO الافتراضية. النسخة الخفيفة بتشيله برضه لأنه مطلوب، ولو القياس على 768 ميجا طلّع إنه مش مستعمل، بنرجع بالأرقام ونقول، مش بنبدّله من نفسنا.

## ٥. الحركة والشفافية

- **مفتاح "المؤثرات":** شغال أو مقفول. لما يشتغل: قائمة ابدأ تفتح بـ fade + حركة قصيرة (150–200 مللي)، البانل يختفي ويظهر بنعومة، الإشعارات تدخل من اليمين، وصفحات الإعدادات تتبدّل بحركة.
- **"الشفافية":** سلايدر من 0 لـ 100% على البانل والقوائم، لأن صخر هو اللي بيرسمها. شفافية نوافذ البرامج نفسها مش في النسخة الأولى، لأنها محتاجة كومبوزيتور تقيل (blur وتأثيرات) وده يضرب الجهاز القديم.
- **"وضع الأجهزة الضعيفة":** بيقفل الحركة والشفافية، يحوّل الألوان لصلبة، ويصغّر كاش الأيقونات والخطوط. بيتفعّل لوحده أول تشغيل لو الرام أقل من 2 جيجا أو المعالج نواة واحدة، والمستخدم يقدر يغيّره من الإعدادات.
- **كل الإعدادات في `~/.config/sakhr/settings.conf` كمان**، عشان تتظبط من غير واجهة، وتتوزّع جاهزة مع الـ ISO.

## ٦. بره النطاق في النسخة الأولى

- مفيش كومبوزيتور ولا مدير نوافذ من عندنا (بنستخدم اللي في التوزيعة).
- مفيش متصفح ولا محرك ويب جوه الواجهة.
- مفيش مدير ملفات ولا متجر ولا مثبّت من عندنا؛ صخر بينادي على اللي في التوزيعة: دولفين للملفات، ومتجر عنتر اللي فوق `apk` للتطبيقات.
- مفيش blur ولا تأثيرات 3D، ولا ثيمات تتحمّل من النت، ولا API للإضافات.
- مفيش لمس/موبايل، ولا macOS/Windows/BSD.
- أكتر من شاشة: النسخة الأولى بتفتح بانل واحد على الشاشة الأساسية.
- مفيش تحديث تلقائي للواجهة؛ التحديث بييجي مع حزم التوزيعة.

## ٧. الخطوات

1. القياس اللي فوق، وتقرير مكتوب هنا في المستودع.
2. البانل + قائمة ابدأ + الإعدادات، بالعربي الأول، وبناء واحد على ألباين.
3. تجربة على جهاز P4 الحقيقي، وبعدها deb وrpm وPKGBUILD.

</div>

---

# Sakhr — interface plan, version 1

## 1. What Sakhr is

Sakhr is the interface: the panel, the start menu, desktop icons, the notification centre, quick settings, and its own Settings app. **It is not a distro, and it is not a window manager.**

It draws the desktop and leaves windows, focus and stacking to the distro's window manager: `labwc` under Wayland, `openbox` under X11. That is why the same build installs on AntarLinuxOS, Alpine, Debian, Ubuntu, Fedora and Arch without touching the system, and the distro keeps owning packages and updates.

The default file manager is **Dolphin**, not a generic files app. Its weight is costed in section 4.

**Look** (both mockups in `design/`): the marked-up screen is the reference. A thin panel centred at the bottom, desktop icons on the right, Arabic clock and date, a start menu with search, calm grey with rounded corners. Arabic first, RTL from the first element to the last, Windows-familiar without copying it.

## 2. The stack, and why

| Option | What it is | Memory (estimate) | Problem |
| --- | --- | --- | --- |
| **Qt6 Widgets + Wayland** | Panel and menus in Qt Widgets, running as a layer-shell client under labwc | 100–160 MB for the shell + 25–40 MB for the compositor | drawn on the CPU, so heavy effects are out |
| Qt6 Quick / QML | Same idea, UI in QML | 200–300 MB | QML wants OpenGL; the SiS 330 has no working driver, so it lands on software rendering and eats the CPU |
| Plain C on wlroots | Tiny panel with no toolkit | 15–30 MB | everything from scratch: Arabic shaping, bidi, menus, settings. Years of work |

**Recommendation: Qt6 Widgets + Wayland.** One codebase on every distro carrying Qt6, Arabic shaping and RTL come with Qt, and CPU drawing does not need a working GPU, which is exactly the old-machine case. QML stays for optional effects in the Home edition, and only after it measures as not slowing the machine down.

Rejected up front: Electron or any web engine inside the shell (hundreds of MB on a 1.25 GB machine), and writing our own compositor in v1.

### What it costs on a Pentium 4

- **Disk:** about 22 MiB of Qt6 installed for the shell: `qt6-qtbase` 17.4 + `qt6-qtwayland` 3.5 + `qt6-qtsvg` 0.9 + `qt6-qtimageformats` 0.6 (Alpine v3.25 APKINDEX, sources below).
- **RAM:** estimate 100–160 MB for the shell and 25–40 MB for the compositor, so a full desktop around 200–250 MB before any app. An estimate, not a measurement; measuring is step one.
- **CPU:** Widgets draws on the CPU, so a menu open on a 3 GHz P4 is roughly 100–200 ms, and panel repaints touch a small area only.
- **Transparency:** without OpenGL the compositor runs `WLR_RENDERER=pixman` (software drawing). Fine for a thin strip, bad for a full moving screen.
- **Lighter fallback if the numbers come back bad:** the same look built on `lxqt-panel` (3.8 MiB installed) for the Light edition only.

### Measurement gate before any code

One week: a throwaway Qt6 panel on a 1.25 GB VM and on the P4 itself. Limits: shell ≤ 150 MB RSS, boot to visible panel ≤ 4 s, whole session with the browser open ≤ 900 MB. Pass, and we build on Qt6 Widgets. Fail, and the Light edition keeps LXQt with the Sakhr look while the full edition takes Qt6.

## 3. Where it installs, and how

| Distro | libc | Qt6 there | Package |
| --- | --- | --- | --- |
| AntarLinuxOS 1.x (Alpine 3.25) | musl | qt6-qtbase 6.12.1 | apk |
| Alpine 3.25 | musl | qt6-qtbase 6.12.1 | apk |
| Debian 13 (trixie) | glibc | qt6-base 6.8.2 | deb |
| Ubuntu 24.04 LTS | glibc | qt6-base 6.4.2 (universe) | deb |
| Ubuntu 25.10 | glibc | qt6-base 6.9.2 | deb |
| Fedora 43 | glibc | qt6-qtbase 6.10.3 | rpm |
| Arch | glibc | qt6-base 6.12.1 | PKGBUILD |

- **Two builds, not one:** musl (AntarLinuxOS, Alpine) and glibc (the rest). Qt is never bundled; each build links the distro's Qt so security and updates stay with the distro.
- **Qt floor: 6.5.** Ubuntu 24.04 (6.4.2) sits below it and runs the X11 panel under openbox until it is checked in the packaging pass, or until we build Qt for it. 25.10 clears the floor.
- **What has to exist on every distro:** Qt6 Core/Gui/Widgets/DBus, `qt6-qtwayland`, `wayland` and `wayland-protocols`, `layer-shell-qt`, an Arabic font (`font-noto-naskh-arabic`), `fontconfig` and `harfbuzz`, icons, and a compositor with `wlr-layer-shell` (`labwc`, `sway` or KWin).
- **Alpine specifically:** Qt6 lives in **community**, not main, so the ISO must have that repo enabled. `layer-shell-qt` 6.8.4 and `labwc` 0.20.3 are in community too.
- **Packaging:** `apk` for AntarLinuxOS and Alpine first (then an Alpine community submission attempt), `deb` for Debian 13 and Ubuntu, `rpm` for Fedora 43+, `PKGBUILD` for Arch, and a source tarball with CMake for everyone else. No Flatpak, AppImage or Snap in v1.
- **Session:** a `sakhr-session` script starts the compositor and the shell and drops a `wayland-sessions` entry so it appears on the login screen.

## 4. The file manager: Dolphin

Dolphin is the default file manager, as in the marked-up mockup.

It comes from the same Qt family (KDE Frameworks), so it does not drag in a second toolkit, but it does pull KDE libraries. Numbers from the Alpine v3.25 x86 index:

- `dolphin` itself: 3.1 MiB installed.
- With everything it depends on: 124 packages, 90 MiB (excluding `mesa` and `llvm`).
- Against a light Qt file manager such as `pcmanfm-qt`: 38 packages, 20 MiB. So Dolphin adds about **94 packages and 73 MiB**, the heaviest of them `samba-libs` (21.2 MiB) for network browsing, plus `kio-extras`, `qt6-qtmultimedia` and `udisks2`.
- On Arch the package alone is 16.3 MiB installed, and Debian 13 ships it under the same name.

On a weak machine: Dolphin costs an estimated 60-120 MB of RAM with a folder open and takes roughly 2-4 s to start on a P4, making it the heaviest app in the default set.

To keep it usable: it is not preloaded at login, Baloo indexing is off (`baloo-libs` comes with it), and thumbnails and previews are off in the ISO defaults. The Light edition ships it too, because it is required; if the 768 MB measurement shows it is not usable there, we come back with the numbers instead of swapping it ourselves.

## 5. Animation and transparency

- **Effects switch:** on or off. When on: the start menu fades and slides in over 150–200 ms, the panel hides and returns smoothly, notifications slide in from the right, settings pages animate.
- **Transparency:** a slider from 0 to 100% on the panel and menus, because Sakhr draws those itself. Transparency of other apps' windows is not in v1; it needs a heavy compositor with blur, which is the wrong trade on old hardware.
- **Weak-device mode:** turns off animation and transparency, switches to solid colours, and shrinks the icon and font caches. It switches itself on at first run when RAM is under 2 GB or the CPU has one core, and the user can change it.
- **Everything is also in `~/.config/sakhr/settings.conf`**, so it can be set without the GUI and shipped pre-set in the ISO.

## 6. Out of scope for v1

- No compositor or window manager of our own; we use the distro's.
- No browser or web engine inside the shell.
- No file manager, store or installer of our own; Sakhr calls the distro's: Dolphin for files, and Antar's store over `apk` for apps.
- No blur or 3D effects, no downloadable themes, no extension API.
- No touch or mobile UI, no macOS/Windows/BSD.
- Multi-monitor: v1 puts one panel on the primary screen.
- No self-updater; updates arrive with the distro's packages.

## 7. Next steps

1. The measurement above, with the report committed here.
2. Panel + start menu + settings, Arabic first, one build on Alpine.
3. Run it on the real P4, then the deb, rpm and PKGBUILD.

## Sources

Package facts, checked 11 December 2026:

- Alpine v3.25 package index: https://pkgs.alpinelinux.org/packages?name=qt6-qtbase&branch=v3.25&repo=community&arch=x86
- Alpine v3.25 qt6-qtwayland: https://pkgs.alpinelinux.org/packages?name=qt6-qtwayland&branch=v3.25&repo=community&arch=x86
- Alpine v3.25 qt6-qtdeclarative: https://pkgs.alpinelinux.org/packages?name=qt6-qtdeclarative&branch=v3.25&arch=x86
- Alpine v3.25 labwc: https://pkgs.alpinelinux.org/packages?name=labwc&branch=v3.25&arch=x86
- Alpine v3.25 raw index used for versions and installed sizes (`layer-shell-qt`, fonts, `lxqt-panel`, Qt sizes): https://dl-cdn.alpinelinux.org/alpine/v3.25/community/x86/APKINDEX.tar.gz
- Debian 13 qt6-base: https://tracker.debian.org/pkg/qt6-base
- Debian 13 qt6-wayland: https://tracker.debian.org/pkg/qt6-wayland
- Debian 13 layer-shell-qt: https://tracker.debian.org/pkg/layer-shell-qt
- Ubuntu 24.04 qt6-base-dev: https://packages.ubuntu.com/noble/qt6-base-dev
- Ubuntu 24.04 qt6-wayland: https://packages.ubuntu.com/noble/qt6-wayland
- Ubuntu 25.10 qt6-base-dev: https://packages.ubuntu.com/questing/qt6-base-dev
- Fedora qt6-qtbase: https://packages.fedoraproject.org/pkgs/qt6-qtbase/qt6-qtbase/
- Fedora qt6-qtwayland: https://packages.fedoraproject.org/pkgs/qt6-qtwayland/qt6-qtwayland/
- Arch qt6-base: https://archlinux.org/packages/extra/x86_64/qt6-base/
- Arch qt6-wayland: https://archlinux.org/packages/extra/x86_64/qt6-wayland/
- Arch dolphin: https://archlinux.org/packages/extra/x86_64/dolphin/
- Debian 13 dolphin: https://tracker.debian.org/pkg/dolphin
