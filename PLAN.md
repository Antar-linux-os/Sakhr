<div align="right">

# خطة صخر — النسخة الأولى

**Sakhr — the interface plan, version 1**

</div>

---

<div align="right">

## ١. صخر إيه بالظبط

صخر هو الواجهة: الشريط (البانل)، قائمة ابدأ، أيقونات سطح المكتب، مركز الإشعارات، الإعدادات السريعة (الصوت والشبكة)، وبرنامج الإعدادات بتاعه. **مش توزيعة، ومش مدير نوافذ.**

بيشتغل فوق التوزيعة: هو بيرسم سطح المكتب بس، ومدير النوافذ بتاع التوزيعة هو اللي بيفتح النوافذ ويقفلها ويحركها. على Wayland بنشتغل تحت `labwc`، وعلى X11 تحت `openbox`. عشان كده نفس الحزمة تتركّب على عنتر وألباين ودبيان وأوبونتو وفيدورا وآرش من غير ما تلمس النظام نفسه، والتوزيعة تفضل هي اللي بتدير الحزم والتحديثات.

مدير الملفات جزء من صخر نفسه، عربي و RTL، ومش تطبيق جاهز من التوزيعة: واجهتنا فوق محرك `libfm-qt`. تفاصيله في القسم ٤.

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

**قاعدة إعادة الاستخدام:** بناخد مكتبات (LGPL) مش تطبيقات كاملة (GPL). البانل وقائمة ابدأ وعمود الأيقونات وسطح المكتب كودنا، مدير الملفات كودنا فوق محرك `libfm-qt`، والإعدادات كودنا فوق أدوات التوزيعة. والشكل في `design/` هو المرجع الملزم، وأي حاجة بنعيد استخدامها بتتظبط عليه.

### التكلفة على بنتيوم 4

- **ديسك:** اللي الواجهة محتاجاه من Qt6 حوالي 22 ميجا مركّبة: `qt6-qtbase` 17.4 + `qt6-qtwayland` 3.5 + `qt6-qtsvg` 0.9 + `qt6-qtimageformats` 0.6 (أرقام APKINDEX بتاع ألباين v3.25، تحت في المصادر).
- **رام:** تقدير 100–160 ميجا للواجهة و25–40 للكومبوزيتور، يعني سطح مكتب كامل في حدود 200–250 ميجا قبل أي برنامج. ده تقدير مش قياس، والقياس هو أول حاجة في الخطة.
- **معالج:** Qt Widgets بيرسم على المعالج، ففتح قائمة على P4 3 جيجا هرتز تقريباً 100–200 مللي، وإعادة رسم البانل مساحة صغيرة فمش حاسّة.
- **الشفافية:** على جهاز ملوش OpenGL الكومبوزيتور بيشتغل بـ `WLR_RENDERER=pixman` (رسم برمجي). ده كويس لشريط رفيع، ووحش لشاشة كاملة بتتحرك.
- **البديل الأخف لو القياس طلع وحش:** نفس الشكل مبني على `lxqt-panel` (3.8 ميجا مركّبة) بدل واجهة كاملة من عندنا، للنسخة الخفيفة بس، وبيمر بنفس حد الشكل في القسم ٧.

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

## ٤. مدير الملفات: على نواة موجودة

قرار: مدير الملفات بتاعنا، بس مش من الصفر. بنبني على **libfm-qt**، النواة اللي pcmanfm-qt شغال عليها، ورخصتها LGPL. الشكل والاختصارات والتفاصيل بتاعتنا.

**ليه مكتبة مش fork:** اللي بيكتب مدير ملفات بيكتب حاجتين: المحرك (نسخ ونقل وحذف وسلة وتركيب أقراص وصور مصغّرة وأنواع ملفات ومراقبة تغيير)، والواجهة. المحرك هو اللي بياخد الوقت، وهو اللي فيه الأخطاء اللي بتضيّع ملفات. `libfm-qt` بيدينا المحرك جاهز ومجرّب من 2015، ورخصته LGPL فبنديه من غير ما نلمس MIT بتاعنا.

**اللي بناخده جاهز:** عمليات الملفات بمعالجة تعارضات، السلة عن طريق GIO، تركيب الأقراص والوسائط عن طريق GIO وudisks2، الصور المصغّرة، كشف نوع الملف، مراقبة المجلدات، وموديل المسارات.

**اللي بيفضل بتاعنا:** الواجهة كلها (شريط علوي، سايدبار، breadcrumb، تبويبات، صندوق بحث، عرض أيقونات وقائمة وتفاصيل)، الرمادي بتاع صخر، تفاصيل RTL، اختصارات القسم ٥، والربط مع إعدادات الواجهة.

**ليه مش fork لـ pcmanfm-qt:** ثلاث أسباب. الأول الترخيص: README بتاع pcmanfm-qt بيقول GPLv2 أو أحدث، وAlpine كاتب في الميتاداتا LGPL-2.0-or-later، والاتنين مش متفقين، فأي fork لازم يتأكد الأول وبيبقى GPL جوّه مستودع MIT. التاني إن اللي محتاجينه هو المحرك مش الشكل، وشكل pcmanfm-qt هو بالظبط اللي بيتخانق مع تصميمنا. التالت إن الـ fork بيفضل يعمل merge مع upstream كل إصدار، وأول ما نغيّر التخطيط الـ merge بيبقى وجع.

**الوزن** (APKINDEX بتاع ألباين v3.25 x86، الزيادة فوق Qt اللي الواجهة محتاجاه أصلاً):

| الطريق | زيادة الحزم | زيادة الديسك |
| --- | --- | --- |
| `libfm-qt` تحت واجهتنا | 5 حزم | 2.2 ميجا |
| fork لـ `pcmanfm-qt` | 8 حزم | 3.5 ميجا |
| دولفين (للمقارنة) | 168 حزمة | 268 ميجا، منها `breeze-icons` 57.4 و`samba-libs` 21.2 و`kio` 14.6 |

**الوقت:** من 10–14 أسبوع لـ **6–9 أسابيع**، وأول نسخة تتفتح وتستعمل بعد 4–5 أسابيع، لأن المحرك مش علينا.

**النسخة الأولى بتغطي:** تصفح بالسايدبار وbreadcrumb وكتابة مسار، عرض أيقونات وقائمة وتفاصيل وترتيب، نسخ ونقل وإعادة تسمية ومجلد جديد وقص ولصق وسحب وإفلات، حذف لسلة المحذوفات وحذف نهائي بتأكيد، طابور عمليات وتعارض أسماء (تخطي/استبدال/إعادة تسمية/طبّق على الكل)، تبويبات، بحث بالاسم في المجلد الحالي وفي كل الأماكن، صور مصغّرة بحد أقصى ومعاينة سريعة بزرار المسافة، فك وضغط zip وtar.gz وtar.xz بأدوات التوزيعة، صلاحيات الملف والمجلد مع polkit لعمليات root، أقراص ووسائط من `udisks2`، وسلة متوافقة مع freedesktop.

**اللي بيستنى:** مشاركة الشبكة (SMB/NFS/SSH) رغم إن المحرك بيدعمها، لأنها بتجر `samba-libs` (21.2 ميجا)؛ بحث في محتوى الملفات والوسوم؛ معاينة فيديو وصوت؛ نافذتين متقابلين وإعادة تسمية بالجملة؛ إضافات وقوائم خدمة.

**الترخيص:** MIT بتاعنا فاضل زي ما هو. `libfm-qt` ربط ديناميكي، ومفيش كود GPL بيدخل المستودع.

**الخطر:** المحرك بيعمل العمليات، وإحنا مسؤولين عن الواجهة اللي بتأكد وبتعرض التعارض وبتخلي "حذف" يروح السلة. عشان كده الاختبار على نسخ من مجلدات حقيقية مش مجلدات فاضية، والحذف النهائي مش بيتعمل من غير تأكيد واضح.

## ٥. اختصارات ويندوز ١٠

المطلوب: نفس الاختصارات ونفس الحركة اللي في ويندوز ١٠، من زرار ويندوز نفسه لحد نسخ ولصق وديليت.

**مين بيملك كل طبقة:**

- **libinput وXKB:** مفاتيح الكيبورد نفسها وتبديل اللغة.
- **الكومبوزيتور (labwc على Wayland، openbox على X11):** الاختصارات العامة، تبديل النوافذ، قفل النافذة، تثبيت النوافذ، مساحات العمل.
- **صخر:** قائمة ابدأ، البانل، سطح المكتب، الإعدادات السريعة، وكل تطبيق بتاعنا (مدير الملفات، مدير المهام، أداة التصوير).
- **تطبيقات غيرنا:** اختصاراتها جوّاها هي، ومش في إيدنا.

| الاختصار | في ويندوز ١٠ | مين بيملكه | اللي بنضمنه |
| --- | --- | --- | --- |
| Win لوحده | يفتح قائمة ابدأ، وبضغطة تانية يقفلها | صخر + الكومبوزيتور | مضمون: بتفتح على الضغط نفسه. لو دوسنا معاه حرف تاني، القائمة بتقفل في نفس اللحظة والأمر بيتنفذ. (ويندوز نفسه بيفتحها على الإفلات عشان كده بالظبط، فممكن تلمح وميض خفيف في تركيبات زي Win+E.) |
| Win+E | مستكشف الملفات | صخر | مضمون: بيفتح مدير الملفات بتاعنا. |
| Win+D | عرض سطح المكتب | صخر + الكومبوزيتور | مضمون لو labwc عنده عرض سطح المكتب؛ لو لأ، بنعملها بأداة بتصغّر كل النوافذ. بنتأكد في التجربة الأولى. |
| Win+L | قفل الجهاز | الكومبوزيتور + برنامج القفل | مضمون: بنشحن قافل (swaylock على Wayland، i3lock على X11) وبنربطه. |
| Win+S | البحث | صخر | مضمون: بيفتح بحث قائمة ابدأ. |
| Win+I | الإعدادات | صخر | مضمون. |
| Win+A | مركز الإجراءات | صخر | مضمون: الإعدادات السريعة (صوت، شبكة، إضاءة، بلوتوث). |
| Win+X | قائمة النظام | صخر | مضمون: طرفية، إعدادات، مدير المهام، إعادة تشغيل، إطفاء. |
| Win+1..9 | يفتح التطبيق المثبّت في المكان ده في شريط المهام | صخر | مضمون. |
| Win+الأسهم | تثبيت النافذة على نص أو ربع الشاشة | الكومبوزيتور | مضمون لو labwc بيدعمها بالكيبورد؛ لو لأ، بنعملها بأداة بتحجّم النافذة النشطة. بنتأكد في التجربة الأولى. |
| Alt+Tab | تبديل النوافذ | الكومبوزيتور | مضمون من labwc، وبنظبط الترتيب والاتجاه للعربي. |
| Win+Tab | عرض كل النوافذ (Task View) | الكومبوزيتور | **مش في النسخة الأولى**: محتاج عرض من الكومبوزيتور نفسه، وlabwc ملوش overview جاهز. البديل Alt+Tab، ونقرر بعد التجربة لو نضيفه في v2. |
| Alt+F4 | قفل النافذة | الكومبوزيتور | مضمون. |
| Ctrl+Shift+Esc | مدير المهام | صخر | مضمون: مدير مهام صغير بتاعنا (عمليات، معالج، رام، إنهاء عملية)، لأن التوزيعة ممكن يكون فيها واحد أو لأ. |
| PrintScreen | تصوير الشاشة | صخر + أداة التصوير | مضمون: بيفتح أداة التصوير اللي في التوزيعة، وأداتنا في v2. الحفظ على طول بـ Win+PrintScreen في v2. |
| Alt+Shift و Ctrl+Shift | تبديل لغة الكيبورد | XKB في الكومبوزيتور | مضمون: بنحط `grp:alt_shift_toggle` و`grp:ctrl_shift_toggle` في إعداد الكيبورد، وبنشحن تخطيط `ara`. |
| Win+Space | تبديل اللغة | صخر + XKB | مضمون: بنربطها على نفس تبديل المجموعة. |
| Ctrl+C / X / V / A / Z | نسخ، قص، لصق، تحديد الكل، تراجع | التطبيق | مضمون في تطبيقاتنا (Qt بيديهم جاهزين)، وفي غيرنا بيعتمد على التطبيق: أغلب تطبيقات Qt وGTK بتستخدم نفس الاختصارات. |
| Delete | حذف لسلة المحذوفات | التطبيق | مضمون في مدير الملفات بتاعنا، وغيرنا بيعتمد على التطبيق. |
| Shift+Delete | حذف نهائي بتأكيد | التطبيق | مضمون عندنا. |
| F2 | إعادة تسمية | التطبيق | مضمون عندنا. |
| Ctrl+Shift+N | مجلد جديد | التطبيق | مضمون عندنا. |
| Alt+Enter | خصائص | التطبيق | مضمون عندنا. |
| F5 | تحديث | التطبيق | مضمون عندنا. |
| Ctrl+F | بحث | التطبيق | مضمون عندنا. |

**اللي مش بنقدر نضمنه:** أي اختصار جوّه تطبيق مش بتاعنا. لو المستخدم فتح Firefox أو LibreOffice، الاختصارات هناك بتاعة التطبيق. اللي بنعمله إننا نختار تطبيقات بتستخدم اختصارات ويندوز (Firefox وLibreOffice بيعملوا كده)، ونكتب في الدليل اللي بيختلف.

**التكلفة:** حوالي 1–2 أسبوع زيادة على ميزانية الواجهة: إعداد الكومبوزيتور، ومساعد صغير لزرار ويندوز، والقافل، ومدير المهام الصغير، وربط التصوير واللغة. أما اختصارات مدير الملفات فهي جوّه الـ6–9 أسابيع بتوعه.

## ٦. الإعدادات: نفس أبواب ويندوز

اللي جاي من ويندوز لازم يلاقي اللي كان بيعمله في إعدادات ويندوز في نفس المكان، بس بأسلوبنا: رمادي هادي، RTL، قائمة الأقسام على اليمين، وبحث واحد فوق.

**قرار: الإعدادات بتاعتنا، ومش fork لـ lxqt-config.** الحزمة موجودة في ألباين (2.4.0-r1، رخصتها LGPL)، وجوّاها موديولات جاهزة: `lxqt-config-appearance` و`-brightness` و`-file-associations` و`-input` و`-locale` و`-monitor`. بس تلات حاجات بتخلي الـ fork مش صفقة رابحة: وزنها 20 حزمة و17.3 ميجا زيادة على Qt بتاع الواجهة، منها `gtk+3.0` لوحده 10.6 ميجا، ومعاها `libkscreen` و`kwindowsystem` و`liblxqt`؛ وكل موديول تطبيق لوحده بشكل LXQt بينما إحنا عايزين نافذة واحدة بأبواب ويندوز؛ واللي جواها أصلاً أغلفة رقيقة على نفس الأدوات اللي إحنا هنكلّمها (xrandr وlibkscreen وsetxkbmap وlocale)، يعني مش بتوفر طبقة الموصّلات اللي هي الشغل الحقيقي. اللي بنعمله بدل كده: صفحتين من الأصعب (الشاشات، والإدخال) بيفتحوا `lxqt-config-monitor` و`lxqt-config-input` في النسخة الأولى لو التوزيعة عندها الحزمة، كحل مؤقت (تشغيل برنامج جاهز، مش fork ولا ترخيص جديد)، وبعدها بنكتبهم.

**طبقة الموصّلات:** الإعدادات واجهة واحدة، وتحتها موصّل صغير لكل توزيعة: NetworkManager أو connman/iwd للشبكة، PipeWire وWirePlumber للصوت، bluez وblueman للبلوتوث، udisks2 وpolkit للتخزين والصلاحيات، `setup-keymap`/`setup-timezone` في ألباين أو `localectl`/`timedatectl` على التوزيعات اللي فيها systemd، ومدير الحزم: apk أو apt أو dnf أو pacman. نفس الشاشة، وكل توزيعة بيتكلم معاها بلغتها.

| القسم | في ويندوز ١٠ | في صخر | اللي بيشغّله، وملاحظة صريحة |
| --- | --- | --- | --- |
| النظام | الشاشة، الصوت، الإشعارات، الطاقة، التخزين، عن النظام | نفس الأبواب: سطوع ودقة، مخرج ومدخل الصوت، إشعارات لكل تطبيق، سكون وإطفاء، مساحات الأقراص، "عن النظام" | PipeWire وWirePlumber للصوت، upower للبطارية، udisks2 للتخزين، سطوع من sysfs، الدقة من الكومبوزيتور |
| الأجهزة | بلوتوث، طابعات، ماوس، كيبورد، كاميرا، USB | بلوتوث (إقران)، ماوس ولوحة مفاتيح، كاميرا لو موجودة، USB | bluez وblueman، وlibinput. **الطابعات بتستنى**: محتاجة CUPS وواجهة إدارة، فمش في النسخة الأولى |
| الشبكة والإنترنت | Wi-Fi، إيثرنت، VPN، وضع الطيران، البروكسي | نفس القائمة | NetworkManager 1.58 في ألباين، أو connman/iwd على النسخ الخفيفة. **VPN** بيظهر لو التوزيعة شحنته |
| التخصيص | خلفية، ألوان، شاشة القفل، ثيمات، شريط المهام، الخطوط، تأثيرات الشفافية | خلفية، لون التمييز، فاتح/داكن، شاشة القفل، البانل (مكانه وحجمه)، قائمة ابدأ، الخطوط، **والمؤثرات والشفافية ووضع الأجهزة الضعيفة** هنا | إعدادات صخر نفسها في `~/.config/sakhr/settings.conf`. ده المكان اللي ويندوز بيحط فيه اللي في الألوان وسهولة الوصول |
| التطبيقات | المثبتة، الافتراضية، بدء التشغيل، إزالة | نفس الحاجات | قاعدة حزم التوزيعة (apk/apt/dnf/pacman)، و`xdg-mime` للافتراضي، وXDG autostart للبدء |
| الحسابات | حساب مايكروسوفت، العائلة، المزامنة | **حساب محلي بس**: الاسم، الصورة، تغيير كلمة السر، دخول تلقائي | `adduser` و`passwd` في ألباين. **مفيش حساب سحابي ولا مزامنة**، وده مش نقص: مفيش بيانات بتطلع من الجهاز |
| الوقت واللغة | التاريخ والوقت، المنطقة الزمنية، اللغة، الكيبورد | نفسها، وكمان أرقام عربية-هندية أو لاتينية، وتقويم هجري في البانل | `setup-timezone` و`setup-keymap` من `alpine-conf` في ألباين، و`timedatectl`/`localectl` على التوزيعات اللي فيها systemd. **ألباين مفيهاش systemd ولا localectl**، فالموصّل بيتعامل مع الاتنين |
| الألعاب | Game Bar، الالتقاط، وضع اللعب | **مفيش Game Bar ومش هنقلده**. بنعرض تفعيل GameMode وMangoHud لو مثبتين، وحالة Steam لو موجود | gamemode وmangohud موجودين في ألباين. **Steam مش في مستودعات ألباين**، فبيجي Flatpak أو من بره |
| سهولة الوصول | قارئ شاشة، تكبير، مؤشر، تباين، تقليل الحركة | تكبير النص، مؤشر كبير، تباين عالي، **تقليل الحركة** (نفس مفتاح وضع الأجهزة الضعيفة) | إعدادات صخر وFontconfig. **قارئ الشاشة مش في النسخة الأولى** |
| الخصوصية | التشخيص، سجل النشاط، الموقع، الكاميرا والمايك | الصفحة بتقول الحقيقة: **مفيش تيليمتري بيتبعت** ومفيش سجل نشاط. واللي بنعرضه إن منع الكاميرا والمايك لكل تطبيق مش مفروض على مستوى النظام في النسخة الأولى | مفيش خدمة تتبّع في التوزيعة، فمفيش مفتاح نعمله |
| التحديث والأمان | Windows Update، Defender، BitLocker، التنشيط | **التحديثات** من مدير حزم التوزيعة: آخر فحص، تحديث دلوقتي، السجل. وحالة تشفير القرص للقراءة بس لو المثبّت عمل LUKS | apk/apt/dnf/pacman. **مفيش تنشيط** (كله مفتوح المصدر) و**مفيش Defender**؛ ولو التوزيعة فيها جدار ناري بنعرض حالته |

**النسخة الأولى بتغطي:** النظام، الشبكة، التخصيص (بالمؤثرات والشفافية ووضع الأجهزة الضعيفة)، التطبيقات، الوقت واللغة، الحساب المحلي، والتحديثات. **اللي بيستنى:** الطابعات، والألعاب، وقارئ الشاشة، وتفاصيل الخصوصية اللي محتاجة نظام صلاحيات.

**التكلفة:** من 4–6 أسابيع لـ **3–5 أسابيع**، وزايد أسبوع لطبقة الموصّلات. أغلب الشغل مش في الشكل، في التعامل مع كل توزيعة بلغتها.

## ٧. حد الشكل: محدش يعرف إن دي LXQt

اللي يجرّب صخر لازم يقول "مستحيل دي تكون LXQt". الكلام ده بقى معيار قبول، مش نية حسنة.

**كل سطح ظاهر بياخد الرمادي بتاعنا:**

- إطار النوافذ، وزواياه، وأزرار الإغلاق والتصغير والتكبير، وترتيبها في RTL.
- الأشرطة العلوية والأزرار في مدير الملفات والإعدادات.
- السايدبار وbreadcrumb والتبويبات وصندوق البحث وشريط الحالة.
- أيقونات مدير الملفات وعرض الملفات نفسه، بستايل أيقونات واحد بدل ثيم LXQt.
- صفحات الإعدادات كلها، ونافذة "عن صخر".
- القوائم وقوائم الكليك يمين والتلميحات والرسائل.
- مؤشر الماوس.
- مفيش شعار LXQt ولا splash ولا ثيم أيقونات افتراضي بيبان في أي مكان.
- مفيش نص إنجليزي جاهز من upstream في واجهة عربية، ولا مصطلحين مختلفين لنفس الحاجة في شاشتين.

**إزاي بيتأكد:** جولة أول تشغيل بقائمة مكتوبة: كل سطح في القائمة بيتفتح ويتصوّر ويتقارن بالتصميم في `design/`. وأي سطح مش متصبغ ما ينزلش في الإصدار. القائمة بتكبر مع كل شاشة جديدة، والصور بتتحفظ مع الإصدار.

**فين بنقول الحقيقة:** الترخيص والـ README وصفحة "عن صخر" والكريديتس بيقولوا بصراحة إن صخر مبني على Qt و`libfm-qt` وأدوات التوزيعة. الشكل بيخفي الإطار، والتوثيق عمره ما يخفي المصدر.

## ٨. الحركة والشفافية

- **مفتاح "المؤثرات":** شغال أو مقفول. لما يشتغل: قائمة ابدأ تفتح بـ fade + حركة قصيرة (150–200 مللي)، البانل يختفي ويظهر بنعومة، الإشعارات تدخل من اليمين، وصفحات الإعدادات تتبدّل بحركة.
- **"الشفافية":** سلايدر من 0 لـ 100% على البانل والقوائم، لأن صخر هو اللي بيرسمها. شفافية نوافذ البرامج نفسها مش في النسخة الأولى، لأنها محتاجة كومبوزيتور تقيل (blur وتأثيرات) وده يضرب الجهاز القديم.
- **"وضع الأجهزة الضعيفة":** بيقفل الحركة والشفافية، يحوّل الألوان لصلبة، ويصغّر كاش الأيقونات والخطوط. بيتفعّل لوحده أول تشغيل لو الرام أقل من 2 جيجا أو المعالج نواة واحدة، والمستخدم يقدر يغيّره من الإعدادات.
- **كل الإعدادات في `~/.config/sakhr/settings.conf` كمان**، عشان تتظبط من غير واجهة، وتتوزّع جاهزة مع الـ ISO.

## ٩. بره النطاق في النسخة الأولى

- مفيش كومبوزيتور ولا مدير نوافذ من عندنا (بنستخدم اللي في التوزيعة).
- مفيش متصفح ولا محرك ويب جوه الواجهة.
- مفيش متجر ولا مثبّت من عندنا؛ صخر بينادي على متجر عنتر اللي فوق `apk`. مدير الملفات بتاعنا ومش من التوزيعة (القسم ٤).
- مفيش fork لتطبيق GPL جوه المستودع؛ بناخد مكتبات LGPL بس (القسم ٤).
- مفيش blur ولا تأثيرات 3D، ولا ثيمات تتحمّل من النت، ولا API للإضافات.
- مفيش لمس/موبايل، ولا macOS/Windows/BSD.
- أكتر من شاشة: النسخة الأولى بتفتح بانل واحد على الشاشة الأساسية.
- مفيش تحديث تلقائي للواجهة؛ التحديث بييجي مع حزم التوزيعة.

## ١٠. الخطوات

قبل أي حاجة: أسبوع القياس اللي في القسم ٢. بعده الترتيب ده، وكل ميلستون بيطلع حاجة تتشاف.

| الميلستون | اللي هيشوفه ويجرّبه | الأسابيع |
| --- | --- | --- |
| ١. نواة الواجهة | بانل وقائمة ابدأ بتفتح على ضغطة Win، عمود الأيقونات، الإعدادات السريعة، المؤثرات والشفافية ووضع الأجهزة الضعيفة، واختصارات الواجهة اللي في إيدنا (Win+E وWin+D وWin+L وWin+S وWin+I وWin+A وWin+X وWin+1..9 وتبديل اللغة)، ومعاه حزمة `.apk` تجريبية تتركب على عنتر | 6–8 |
| ٢. مدير الملفات | نافذة ملفات عربية من Win+E فوق محرك `libfm-qt`: تصفح وعمليات وتبويبات أول، وبعدها بحث ومعاينات وأرشيف وأقراص. واختصارات القسم ٥ بتشتغل هنا، والشكل بيتصبغ حسب القسم ٧ | 6–9، وأول نسخة تتفتح وتستعمل بعد 4–5 منها |
| ٣. الإعدادات | نافذة إعدادات رمادية بترتيب أبواب ويندوز، نبدأ بالتخصيص والنظام والوقت واللغة (اللي بيخدموا الواجهة)، وبعدهم التطبيقات والحسابات والتحديثات | 3–5، وزايد أسبوع للموصّلات |
| ٤. التغليف الكامل | حزمة `.apk` نهائية لعنتر وألباين، والواجهة تظهر كجلسة في شاشة الدخول، وبعدها deb وrpm وPKGBUILD | 2–3، وبعدها أسبوع لكل عائلة (deb/rpm/PKGBUILD) |

أول حاجة يجرّبها على جهازه هي الميلستون ١ مع الـ apk، يعني حوالي شهرين من أول يوم. المجموع لحد آخر ميلستون حوالي 17–25 أسبوع (4–6 شهور) لمطور واحد، وفيها 1–2 أسبوع تلميع شكل موزّعة على الميلستونات. والوعود اللي في القسمين ٥ و٦ بتتحقق بالترتيب ده: اختصارات الواجهة في ١، اختصارات الملفات في ٢، وأبواب الإعدادات في ٣، وحد الشكل في ٧ بيتطبق على التلاتة قبل أي إصدار.

</div>

---

# Sakhr — interface plan, version 1

## 1. What Sakhr is

Sakhr is the interface: the panel, the start menu, desktop icons, the notification centre, quick settings, and its own Settings app. **It is not a distro, and it is not a window manager.**

It draws the desktop and leaves windows, focus and stacking to the distro's window manager: `labwc` under Wayland, `openbox` under X11. That is why the same build installs on AntarLinuxOS, Alpine, Debian, Ubuntu, Fedora and Arch without touching the system, and the distro keeps owning packages and updates.

The file manager is part of Sakhr itself, Arabic and RTL, not an app taken from the distro: our UI on the `libfm-qt` engine. It is specified in section 4.

**Look** (both mockups in `design/`): the marked-up screen is the reference. A thin panel centred at the bottom, desktop icons on the right, Arabic clock and date, a start menu with search, calm grey with rounded corners. Arabic first, RTL from the first element to the last, Windows-familiar without copying it.

## 2. The stack, and why

| Option | What it is | Memory (estimate) | Problem |
| --- | --- | --- | --- |
| **Qt6 Widgets + Wayland** | Panel and menus in Qt Widgets, running as a layer-shell client under labwc | 100–160 MB for the shell + 25–40 MB for the compositor | drawn on the CPU, so heavy effects are out |
| Qt6 Quick / QML | Same idea, UI in QML | 200–300 MB | QML wants OpenGL; the SiS 330 has no working driver, so it lands on software rendering and eats the CPU |
| Plain C on wlroots | Tiny panel with no toolkit | 15–30 MB | everything from scratch: Arabic shaping, bidi, menus, settings. Years of work |

**Recommendation: Qt6 Widgets + Wayland.** One codebase on every distro carrying Qt6, Arabic shaping and RTL come with Qt, and CPU drawing does not need a working GPU, which is exactly the old-machine case. QML stays for optional effects in the Home edition, and only after it measures as not slowing the machine down.

Rejected up front: Electron or any web engine inside the shell (hundreds of MB on a 1.25 GB machine), and writing our own compositor in v1.

**The reuse rule:** we take libraries (LGPL), not whole applications (GPL). The panel, start menu, icon column and desktop are our code; the file manager is our code on top of the `libfm-qt` engine; Settings is our code over the distro's tools. The design in `design/` is the binding spec, and anything reused gets shaped to it.

### What it costs on a Pentium 4

- **Disk:** about 22 MiB of Qt6 installed for the shell: `qt6-qtbase` 17.4 + `qt6-qtwayland` 3.5 + `qt6-qtsvg` 0.9 + `qt6-qtimageformats` 0.6 (Alpine v3.25 APKINDEX, sources below).
- **RAM:** estimate 100–160 MB for the shell and 25–40 MB for the compositor, so a full desktop around 200–250 MB before any app. An estimate, not a measurement; measuring is step one.
- **CPU:** Widgets draws on the CPU, so a menu open on a 3 GHz P4 is roughly 100–200 ms, and panel repaints touch a small area only.
- **Transparency:** without OpenGL the compositor runs `WLR_RENDERER=pixman` (software drawing). Fine for a thin strip, bad for a full moving screen.
- **Lighter fallback if the numbers come back bad:** the same look built on `lxqt-panel` (3.8 MiB installed) for the Light edition only, held to the same section 7 bar.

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

## 4. The file manager: our UI on an existing engine

The file manager is ours, but not written from zero. It is built on **libfm-qt**, the LGPL engine behind pcmanfm-qt. The look, the shortcuts and the details stay ours.

**Why a library and not a fork:** a file manager is two things, an engine (copy, move, delete, trash, mounts, thumbnails, MIME types, change watching) and a UI. The engine is where the time goes, and where the mistakes that lose files live. `libfm-qt` hands us a tested engine that has been in service since 2015, under LGPL, so MIT stays intact.

**What we take ready-made:** file operations with conflict handling, trash through GIO, mounting drives and removable media through GIO and udisks2, thumbnails, MIME detection, folder watching, and the path model.

**What stays ours:** the whole chrome (toolbar, sidebar, breadcrumb, tabs, search box, icon, list and details views), the Sakhr grey, the RTL details, the section 5 shortcuts, and the wiring into the shell's settings.

**Why not fork pcmanfm-qt:** three reasons. Licence first: its README says GPLv2 or later while Alpine's metadata says LGPL-2.0-or-later, the two disagree, so a fork has to settle that first and lands as GPL inside an MIT repository. Second, what we need is the engine, not the chrome, and pcmanfm-qt's chrome is exactly what fights our design. Third, a fork has to merge upstream every release, and the first layout change makes every merge hurt.

**Weight** (Alpine v3.25 x86 APKINDEX, added on top of the Qt the shell needs anyway):

| Route | Extra packages | Extra disk |
| --- | --- | --- |
| `libfm-qt` under our UI | 5 | 2.2 MiB |
| Forking `pcmanfm-qt` | 8 | 3.5 MiB |
| Dolphin (for comparison) | 168 | 268 MiB, including `breeze-icons` 57.4, `samba-libs` 21.2 and `kio` 14.6 |

**Effort:** down from 10-14 weeks to **6-9**, with a usable first version after 4-5, because the engine is not our work.

**What v1 covers:** browsing with a sidebar, breadcrumb and typed path; icon, list and details views with sorting; copy, move, rename, new folder, cut, paste, drag and drop; delete to trash and permanent delete with confirmation; a progress queue and name conflicts handled as skip, replace, rename or apply to all; tabs; search by name in the current folder and across places; capped thumbnails and Space quick look; unpack and pack zip, tar.gz and tar.xz through the distro's tools; file and folder permissions with polkit for root actions; drives and removable media from `udisks2`; and a freedesktop-compatible trash.

**What waits:** network shares (SMB/NFS/SSH) even though the engine supports them, because they pull `samba-libs` (21.2 MiB); searching file contents and tags; video and audio preview; split view and batch rename; plugins and service menus.

**Licensing:** our MIT stays as it is. `libfm-qt` is linked dynamically, and no GPL code enters the repository.

**The risk:** the engine performs the operations, but we own the UI that confirms, shows conflicts and makes Delete land in the trash. So testing runs on copies of real folders, and a permanent delete never happens without an explicit confirmation.

## 5. Windows 10 shortcuts

The requirement: the same shortcuts and the same behaviour as Windows 10, from the Windows key itself through copy, paste and delete.

**Who owns each layer:**

- **libinput and XKB:** the keys themselves, and keyboard layout switching.
- **The compositor (labwc on Wayland, openbox on X11):** global binds, window switching, closing windows, snapping, workspaces.
- **Sakhr:** start menu, panel, desktop, quick settings, and every app of ours (file manager, task manager, screenshot).
- **Other people's apps:** their shortcuts live inside them and are not ours to promise.

| Shortcut | Windows 10 | Owner | What we guarantee |
| --- | --- | --- | --- |
| Win alone | Opens Start, pressing again closes it | Sakhr + compositor | Guaranteed, and it opens on the press itself. If another key joins the gesture the menu closes the same moment and the action runs. (Windows opens on release for exactly this reason, so a Win+E style combo may show a brief flash.) |
| Win+E | File Explorer | Sakhr | Guaranteed: opens our file manager. |
| Win+D | Show desktop | Sakhr + compositor | Guaranteed if labwc has a show-desktop action; otherwise a small helper iconifies every window. Confirmed in the first spike. |
| Win+L | Lock | Compositor + locker | Guaranteed: we ship a locker (swaylock on Wayland, i3lock on X11) and bind it. |
| Win+S | Search | Sakhr | Guaranteed: opens start-menu search. |
| Win+I | Settings | Sakhr | Guaranteed. |
| Win+A | Action centre | Sakhr | Guaranteed: quick settings (sound, network, brightness, Bluetooth). |
| Win+X | Power menu | Sakhr | Guaranteed: terminal, settings, task manager, restart, shut down. |
| Win+1..9 | Launch the app pinned in that taskbar slot | Sakhr | Guaranteed. |
| Win+arrows | Snap to half or quarter | Compositor | Guaranteed if labwc snaps from the keyboard; otherwise a helper resizes the active window. Confirmed in the first spike. |
| Alt+Tab | Switch windows | Compositor | Guaranteed by labwc, with the ordering and direction set for Arabic. |
| Win+Tab | Task view | Compositor | **Not in v1**: an overview needs the compositor to draw it and labwc has none ready. Alt+Tab is the substitute; we decide after the spike whether v2 adds it. |
| Alt+F4 | Close window | Compositor | Guaranteed. |
| Ctrl+Shift+Esc | Task manager | Sakhr | Guaranteed: a small task manager of ours (processes, CPU, RAM, kill), because the distro may or may not ship one. |
| PrintScreen | Screenshot | Sakhr + screenshot tool | Guaranteed: opens the distro's screenshot tool; ours lands in v2, and Win+PrintScreen saving straight to a file is v2 too. |
| Alt+Shift and Ctrl+Shift | Switch keyboard language | XKB in the compositor | Guaranteed: `grp:alt_shift_toggle` and `grp:ctrl_shift_toggle` in the keyboard config, with the `ara` layout shipped. |
| Win+Space | Switch language | Sakhr + XKB | Guaranteed: bound to the same group switch. |
| Ctrl+C / X / V / A / Z | Copy, cut, paste, select all, undo | The app | Guaranteed in our apps (Qt provides them), and up to the app elsewhere: most Qt and GTK apps use the same keys. |
| Delete | Move to trash | The app | Guaranteed in our file manager, up to the app elsewhere. |
| Shift+Delete | Delete for good, with confirmation | The app | Guaranteed in ours. |
| F2 | Rename | The app | Guaranteed in ours. |
| Ctrl+Shift+N | New folder | The app | Guaranteed in ours. |
| Alt+Enter | Properties | The app | Guaranteed in ours. |
| F5 | Refresh | The app | Guaranteed in ours. |
| Ctrl+F | Search | The app | Guaranteed in ours. |

**What we cannot promise:** any shortcut inside an app that is not ours. Once someone opens Firefox or LibreOffice, those shortcuts belong to that app. What we do is choose apps that already follow Windows keys (Firefox and LibreOffice do) and list the differences in the guide.

**Cost:** about 1-2 extra weeks on the shell budget: the compositor config, a small helper for the Windows key, the locker, the small task manager, and wiring the screenshot and language switching. The file manager's own shortcuts are inside its 6-9 weeks.

## 6. Settings, in Windows 10's order

Someone arriving from Windows should find what they used to do in Windows Settings in the same place, in our own style: calm grey, RTL, the category list on the right, one search box at the top.

**Decision: Settings is ours, not a fork of lxqt-config.** The package is on Alpine (2.4.0-r1, LGPL) and carries ready modules: `lxqt-config-appearance`, `-brightness`, `-file-associations`, `-input`, `-locale`, `-monitor`. Three things make the fork a bad trade: it costs 20 packages and 17.3 MiB on top of the shell's Qt, including `gtk+3.0` at 10.6 MiB with `libkscreen`, `kwindowsystem` and `liblxqt`; every module is a separate app in LXQt's own look while we need one window with Windows' categories; and its modules are thin front-ends over the same tools we would call anyway (xrandr, libkscreen, setxkbmap, locale), so it does not save the adapter layer, which is the real work. Instead, the two hardest pages (displays and input) open `lxqt-config-monitor` and `lxqt-config-input` in v1 when the distro has the package, as a stopgap (running a finished program, not a fork and not a new licence), and we replace them later.

**An adapter layer:** one Settings UI, with a small adapter under it per distro: NetworkManager or connman/iwd for network, PipeWire and WirePlumber for sound, bluez and blueman for Bluetooth, udisks2 and polkit for storage and permissions, `setup-keymap`/`setup-timezone` on Alpine or `localectl`/`timedatectl` where systemd is present, and the package manager: apk, apt, dnf or pacman. One screen, each distro addressed in its own language.

| Category | Windows 10 | Sakhr | What backs it, and the honest note |
| --- | --- | --- | --- |
| System | Display, sound, notifications, power, storage, about | Same doors: brightness and resolution, sound out and in, per-app notifications, sleep and shutdown, disk space, an About page | PipeWire and WirePlumber for sound, upower for battery, udisks2 for storage, brightness from sysfs, resolution from the compositor |
| Devices | Bluetooth, printers, mouse, keyboard, camera, USB | Bluetooth pairing, mouse and keyboard, camera if present, USB | bluez and blueman, libinput. **Printers wait**: CUPS plus a management UI is not in v1 |
| Network & Internet | Wi-Fi, Ethernet, VPN, airplane mode, proxy | The same list | NetworkManager 1.58 on Alpine, or connman/iwd on the light builds. **VPN** appears only if the distro ships one |
| Personalisation | Background, colours, lock screen, themes, taskbar, fonts, transparency effects | Background, accent colour, light/dark, lock screen, panel position and size, start menu, fonts, **and the effects, transparency and weak-device controls live here** | Sakhr's own settings in `~/.config/sakhr/settings.conf`. This is where Windows' colours and accessibility switches land |
| Apps | Installed apps, defaults, startup, uninstall | The same | The distro's package database (apk/apt/dnf/pacman), `xdg-mime` for defaults, XDG autostart for startup |
| Accounts | Microsoft account, family, sync | **Local account only**: name, picture, change password, auto-login | `adduser` and `passwd` on Alpine. **No cloud account and no sync**, and that is not a gap: nothing leaves the machine |
| Time & Language | Date and time, time zone, language, keyboard | The same, plus Arabic-Indic or Latin digits and a Hijri date option in the panel | `setup-timezone` and `setup-keymap` from `alpine-conf` on Alpine, `timedatectl`/`localectl` where systemd exists. **Alpine has neither systemd nor localectl**, so the adapter handles both |
| Gaming | Game Bar, captures, game mode | **No Game Bar, and we will not clone it.** It shows GameMode and MangoHud toggles when installed, and Steam's state when present | gamemode and mangohud are packaged on Alpine. **Steam is not in Alpine's repositories**, so it arrives through Flatpak or from outside |
| Ease of Access | Screen reader, magnifier, cursor, contrast, reduce motion | Text scaling, large cursor, high contrast, **reduce motion** (the same switch as weak-device mode) | Sakhr settings and Fontconfig. **A screen reader is not in v1** |
| Privacy | Diagnostics, activity history, location, camera and mic | The page states the truth: **no telemetry is sent**, and there is no activity history. It also says that per-app camera and mic blocking is not enforced by the system in v1 | Nothing in the distro phones home, so there is no switch to fake |
| Update & Security | Windows Update, Defender, BitLocker, activation | **Updates** come from the distro's package manager: last check, update now, history. Disk encryption is shown read-only when the installer set up LUKS | apk/apt/dnf/pacman. **No activation** (it is all open source) and **no Defender**; if the distro has a firewall, its state is shown |

**What the first version of Settings covers:** System, Network, Personalisation (with the effects, transparency and weak-device controls), Apps, Time and Language, the local account, and Updates. **What waits:** printers, Gaming, the screen reader, and the privacy details that need a permission system.

**Cost:** down from 4-6 weeks to **3-5**, plus about a week for the adapter layer. Most of the work is not the UI, it is speaking to each distro in its own language.

## 7. The re-skin bar: nobody should be able to tell it is LXQt

Anyone who tries Sakhr should say "there is no way this is LXQt". That is now an acceptance criterion, not a good intention.

**Every visible surface takes our grey:**

- Window chrome, corners, close, minimise and maximise buttons, and their order in RTL.
- Toolbars and buttons in the file manager and Settings.
- Sidebar, breadcrumb, tabs, search box and status bar.
- The file manager's icons and the file view itself, with one icon style rather than the LXQt theme.
- Every Settings page, and the About box.
- Menus, context menus, tooltips and messages.
- The mouse cursor.
- No LXQt logo, no splash, no default icon theme showing anywhere.
- No leftover upstream English in an Arabic UI, and no two different words for the same thing on two screens.

**How it is checked:** a first-run walkthrough against a written checklist. Every surface on the list is opened, screenshotted and compared with the design in `design/`, and a surface that has not been re-skinned does not ship in a release. The checklist grows with every new screen, and the screenshots are kept with the release.

**Where the truth lives:** the licence, the README, the About box and the credits all state plainly that Sakhr is built on Qt, `libfm-qt` and the distro's tools. The look hides the framework; the documentation never hides the provenance.

## 8. Animation and transparency

- **Effects switch:** on or off. When on: the start menu fades and slides in over 150–200 ms, the panel hides and returns smoothly, notifications slide in from the right, settings pages animate.
- **Transparency:** a slider from 0 to 100% on the panel and menus, because Sakhr draws those itself. Transparency of other apps' windows is not in v1; it needs a heavy compositor with blur, which is the wrong trade on old hardware.
- **Weak-device mode:** turns off animation and transparency, switches to solid colours, and shrinks the icon and font caches. It switches itself on at first run when RAM is under 2 GB or the CPU has one core, and the user can change it.
- **Everything is also in `~/.config/sakhr/settings.conf`**, so it can be set without the GUI and shipped pre-set in the ISO.

## 9. Out of scope for v1

- No compositor or window manager of our own; we use the distro's.
- No browser or web engine inside the shell.
- No store or installer of our own; Sakhr calls Antar's store over `apk`. The file manager is ours, not the distro's (section 4).
- No fork of a GPL application inside the repository; we take LGPL libraries only (section 4).
- No blur or 3D effects, no downloadable themes, no extension API.
- No touch or mobile UI, no macOS/Windows/BSD.
- Multi-monitor: v1 puts one panel on the primary screen.
- No self-updater; updates arrive with the distro's packages.

## 10. Next steps

First the one-week measurement from section 2. Then this order, where every milestone produces something to look at.

| Milestone | What he can see and try | Weeks |
| --- | --- | --- |
| 1. Shell core | Panel and a start menu that opens on the Win key press, the icon column, quick settings, the effects, transparency and weak-device controls, and the shell shortcuts we own (Win+E, Win+D, Win+L, Win+S, Win+I, Win+A, Win+X, Win+1..9, language switching), with a trial `.apk` that installs on AntarLinuxOS | 6-8 |
| 2. Our file manager | An Arabic file window from Win+E on the `libfm-qt` engine: browsing, operations and tabs first, then search, previews, archives and drives. The section 5 shortcuts work here, and the look is re-skinned to the section 7 bar | 6-9, with a usable first version after 4-5 of them |
| 3. Settings | A grey settings window in Windows' category order, starting with Personalisation, System and Time and Language (the ones that back the shell), then Apps, Accounts and Updates | 3-5, plus a week for the adapters |
| 4. Full packaging | A final `.apk` for AntarLinuxOS and Alpine, the shell appearing as a session on the login screen, then deb, rpm and PKGBUILD | 2-3, then about a week per family (deb/rpm/PKGBUILD) |

The first thing he can run on his own machine is milestone 1 with the apk, about two months in. The whole sequence is about 17-25 weeks (4-6 months) for one developer, including 1-2 weeks of visual polish spread across the milestones. The promises in sections 5 and 6 land in this order: the shell shortcuts in 1, the file manager shortcuts in 2, the Settings categories in 3, and the section 7 bar applies to all three before any release.

## Sources

Package facts, checked 11 December 2026. The Dolphin and pcmanfm-qt entries back the comparison table in section 4:

- Alpine v3.25 package index: https://pkgs.alpinelinux.org/packages?name=qt6-qtbase&branch=v3.25&repo=community&arch=x86
- Alpine v3.25 qt6-qtwayland: https://pkgs.alpinelinux.org/packages?name=qt6-qtwayland&branch=v3.25&repo=community&arch=x86
- Alpine v3.25 qt6-qtdeclarative: https://pkgs.alpinelinux.org/packages?name=qt6-qtdeclarative&branch=v3.25&arch=x86
- Alpine v3.25 labwc: https://pkgs.alpinelinux.org/packages?name=labwc&branch=v3.25&arch=x86
- Alpine v3.25 raw index used for versions and installed sizes (`layer-shell-qt`, fonts, `lxqt-panel`, Qt sizes), and for the Settings backends in section 6 (`networkmanager` 1.58.1, `pipewire` 1.6.12, `wireplumber`, `bluez` 5.88, `blueman`, `udisks2` 2.11.0, `polkit` 128, `upower`, `cups`, `alpine-conf` 3.23.0, `gamemode`, `mangohud`). The same index has no `systemd` and no `localectl`, which is why the time and language adapter handles both paths: https://dl-cdn.alpinelinux.org/alpine/v3.25/community/x86/APKINDEX.tar.gz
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
- Alpine libfm-qt 2.4.0: https://pkgs.alpinelinux.org/packages?name=libfm-qt&branch=v3.25&arch=x86
- Alpine pcmanfm-qt 2.4.0: https://pkgs.alpinelinux.org/packages?name=pcmanfm-qt&branch=v3.25&arch=x86
- Alpine lxqt-config 2.4.0: https://pkgs.alpinelinux.org/packages?name=lxqt-config&branch=v3.25&arch=x86
- Upstream licences: https://github.com/lxqt/libfm-qt (LGPL-2.1), https://github.com/lxqt/pcmanfm-qt (README states GPLv2 or later; Alpine's metadata says LGPL-2.0-or-later, the two disagree), https://github.com/lxqt/lxqt-config (LGPL-2.1)
- Package contents and the `license` field inside `.PKGINFO` were read from the packages themselves under https://dl-cdn.alpinelinux.org/alpine/v3.25/community/x86/ (lxqt-config-2.4.0-r1.apk, pcmanfm-qt-2.4.0-r0.apk, libfm-qt-2.4.0-r3.apk)
- Arch dolphin: https://archlinux.org/packages/extra/x86_64/dolphin/
- Debian 13 dolphin: https://tracker.debian.org/pkg/dolphin
