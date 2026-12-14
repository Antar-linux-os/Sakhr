#include "pages.h"

#include "core/shortcuts.h"

#include "ui/alignment.h"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QPair>
#include <QVector>
#include <QColorDialog>
#include <QComboBox>
#include <QFileDialog>
#include <QDir>
#include <QFile>
#include <QPainterPath>
#include <QCoreApplication>
#include <QDialog>
#include <QProcess>
#include <QPushButton>
#include <QTimer>

#include <QFrame>
#include <QLineEdit>
#include <QFileInfo>

#include <pwd.h>
#include <unistd.h>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>

#include "core/arabiccount.h"
#include "core/assets.h"
#include "core/settingsstore.h"
#include "core/theme.h"
#include "tokens.h"
#include "widgets.h"

namespace sakhr::settings {
namespace {

QLabel *text(const QString &content, int pixelSize, const QColor &colour,
             QFont::Weight weight = QFont::Normal, bool capHeight = true)
{
    auto *label = new QLabel(content);
    label->setFont(theme::arabicFont(pixelSize, weight));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, colour);
    label->setPalette(palette);
    label->setAlignment(sakhr::ui::rightTop());
    // Off by default: a wrapping label reports the height of its narrowest
    // layout, which pushes the page past the concept's 330px window and makes
    // the layout squeeze every row. The note and the stub paragraphs turn it
    // back on, because they are sentences.
    label->setWordWrap(false);
    // Arabic fonts carry a tall line box (about 1.7x the size); a label capped
    // at its ascent plus descent keeps the mockup's rhythm, which is why the
    // pane fits the concept's 330px window without shrinking any type.
    if (capHeight) {
        // Arabic fonts carry a line box about 1.7x the size; the mockup's rows
        // are set at about 1.35x, so the label is capped there instead of
        // taking the font's own leading.
        label->setFixedHeight(qRound(pixelSize * 1.35) + 2);
    }
    return label;
}

QFrame *divider()
{
    auto *line = new QFrame();
    line->setFixedHeight(1);
    line->setFrameShape(QFrame::NoFrame);
    line->setStyleSheet(QStringLiteral("background: #d5d8dc;"));
    return line;
}

} // namespace

QLabel *makeRowLabel(const QString &content)
{
    return text(content, tokens::fontRowLabel, tokens::rowLabel, QFont::DemiBold);
}

// ---- SettingsPage -----------------------------------------------------------

SettingsPage::SettingsPage(const QString &title, const QString &subtitle, QWidget *parent)
    : QWidget(parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(tokens::panePaddingH, tokens::panePaddingV, tokens::panePaddingH, 0);
    outer->setSpacing(0);

    column_ = outer;

    auto *titleLabel = text(title, tokens::fontPaneTitle, tokens::paneTitle, QFont::DemiBold);
    titleLabel->setContentsMargins(0, 0, 0, 2);
    outer->addWidget(titleLabel);
    if (!subtitle.isEmpty())
        outer->addWidget(text(subtitle, tokens::fontPaneSubtitle, tokens::paneSubtitle));
    outer->addSpacing(10);
}

void SettingsPage::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), tokens::paneBg);
}

void SettingsPage::addDivider()
{
    auto *line = divider();
    line->setContentsMargins(0, 0, 0, 0);
    column_->addWidget(line);
}

QHBoxLayout *SettingsPage::addRow(const QString &label, const QString &description,
                                  QWidget *control)
{
    auto *row = new QHBoxLayout();
    row->setContentsMargins(0, tokens::rowPaddingV, 0, tokens::rowPaddingV);
    row->setSpacing(tokens::toggleGap);

    auto *words = new QVBoxLayout();
    words->setContentsMargins(0, 0, 0, 0);
    words->setSpacing(2);
    words->addWidget(text(label, tokens::fontRowLabel, tokens::rowLabel, QFont::DemiBold));
    if (!description.isEmpty())
        words->addWidget(text(description, tokens::fontRowDesc, tokens::rowDesc));

    row->addLayout(words, 1);
    if (control) {
        control->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        row->addWidget(control, 0, Qt::AlignVCenter);
    }
    column_->addLayout(row);
    return row;
}

void SettingsPage::addWideRow(const QString &label, const QString &description, QWidget *control)
{
    addRow(label, description, nullptr);
    auto *holder = new QHBoxLayout();
    holder->setContentsMargins(0, 0, 0, tokens::rowPaddingV);
    holder->addWidget(control);
    column_->addLayout(holder);
}

QHBoxLayout *SettingsPage::addCompactRow(const QString &label, QWidget *value)
{
    auto *row = new QHBoxLayout();
    row->setContentsMargins(0, 4, 0, 4);
    row->setSpacing(tokens::toggleGap);
    auto *name = text(label, tokens::fontRowLabel, tokens::rowLabel);
    name->setWordWrap(false);
    row->addWidget(name, 0, Qt::AlignVCenter);
    row->addStretch(1);
    if (value)
        row->addWidget(value, 0, Qt::AlignVCenter);
    column_->addLayout(row);
    return row;
}

void SettingsPage::addNote(const QString &message)
{
    // One sentence, one line: the note is short in every page and the box is
    // the pane's width.
    // Not capped: this label carries the box's padding in its stylesheet, and a
    // fixed height would clip the words inside it.
    auto *note = text(message, tokens::fontNote, tokens::noteText, QFont::Normal, false);
    note->setStyleSheet(QStringLiteral(
        "background: #e6e8ea; border: 1px solid #cfd3d8; border-radius: 5px;"
        "padding: 8px 9px;"));
    column_->addSpacing(tokens::noteMarginTop);
    column_->addWidget(note);
}

// ---- AppearancePage ---------------------------------------------------------

AppearancePage::AppearancePage(SettingsStore *store, QWidget *parent)
    : SettingsPage(QStringLiteral("المظهر والأداء"), QStringLiteral("خفيف على الأجهزة الضعيفة"),
                   parent)
    , store_(store)
{
    addDivider();

    animation_ = new ToggleSwitch(this);
    animationState_ = text(QString(), tokens::fontToggleState, tokens::toggleState);
    animationState_->setWordWrap(false);
    // The concept puts the switch on its own line under the words, at the
    // right of the pane, with the state word to its left.
    addRow(QStringLiteral("التأثيرات"), QStringLiteral("حركة النوافذ والقوائم"), nullptr);
    auto *switchLine = new QHBoxLayout();
    switchLine->setContentsMargins(0, 0, 0, tokens::rowPaddingV);
    switchLine->setSpacing(tokens::toggleGap);
    // Right to left: the switch first, so it lands at the pane's right edge,
    // the state word beside it, and the stretch takes the rest.
    switchLine->addWidget(animation_, 0, Qt::AlignVCenter);
    switchLine->addWidget(animationState_, 0, Qt::AlignVCenter);
    switchLine->addStretch(1);
    column_->addLayout(switchLine);

    addDivider();

    transparency_ = new TokenSlider(this);
    transparency_->setValue(store_ ? store_->transparencyPercent() : 0);
    addWideRow(QStringLiteral("الشفافية"), QStringLiteral("درجة شفافية النوافذ والقوائم"),
               transparency_);

    column_->addStretch(1);
    addNote(QStringLiteral("للأجهزة الضعيفة: أوقف التأثيرات وألغِ الشفافية."));

    if (store_) {
        animation_->setOn(store_->effectsEnabled());
        connect(animation_, &ToggleSwitch::toggled, store_, &SettingsStore::setEffectsEnabled);
        connect(transparency_, &TokenSlider::valueChanged, store_,
                &SettingsStore::setTransparencyPercent);
        connect(store_, &SettingsStore::effectsEnabledChanged, this,
                [this](bool enabled) { animation_->setOn(enabled); });
        connect(store_, &SettingsStore::transparencyPercentChanged, this,
                [this](int value) { transparency_->setValue(value); });
        // Weak mode overrules both controls, so the page follows it rather than
        // showing a switch that is on while the shell behaves as if it is off.
        connect(store_, &SettingsStore::weakModeChanged, this, [this]() {
            animation_->setOn(store_->effectsEnabled());
            transparency_->setValue(store_->transparencyPercent());
            syncState();
        });
    }
    syncState();
    connect(animation_, &ToggleSwitch::toggled, this, [this]() { syncState(); });
}

QString AppearancePage::animationState() const
{
    return animation_->isOn() ? QStringLiteral("مفعّل") : QStringLiteral("متوقف");
}

void AppearancePage::syncState()
{
    animationState_->setText(animationState());
}


// ---- ColoursPage ------------------------------------------------------------

ColoursPage::ColoursPage(SettingsStore *store, QWidget *parent)
    : SettingsPage(QStringLiteral("الألوان والخلفية"),
                   QStringLiteral("الوضع ولون التمييز وصورة الخلفية"), parent)
    , store_(store)
{
    addDivider();

    // ---- الوضع الداكن -------------------------------------------------------
    // Windows 10 puts "Choose your default app mode" here, with Light and Dark
    // as the two answers, and the light one is what it starts on. The switch is
    // the same control the rest of this page uses, so the page reads as one
    // hand.
    dark_ = new ToggleSwitch(this);
    darkState_ = text(QString(), tokens::fontToggleState, tokens::toggleState);
    darkState_->setWordWrap(false);
    addRow(QStringLiteral("الوضع الداكن"),
           QStringLiteral("نوافذ رمادية داكنة بدلاً من الفاتحة"), nullptr);
    auto *darkLine = new QHBoxLayout();
    darkLine->setContentsMargins(0, 0, 0, tokens::rowPaddingV);
    darkLine->setSpacing(tokens::toggleGap);
    darkLine->addWidget(dark_, 0, Qt::AlignVCenter);
    darkLine->addWidget(darkState_, 0, Qt::AlignVCenter);
    darkLine->addStretch(1);
    column_->addLayout(darkLine);

    addDivider();

    // ---- لون التمييز --------------------------------------------------------
    // Eight colours and a way to any other. The first is the edition's own
    // selection blue, so "no choice" and "the blue" are the same pixel.
    auto *accents = new QWidget(this);
    auto *accentLine = new QHBoxLayout(accents);
    accentLine->setContentsMargins(0, 0, 0, tokens::rowPaddingV);
    accentLine->setSpacing(6);
    accentGroup_ = new QButtonGroup(accents);
    accentGroup_->setExclusive(true);
    const QVector<QPair<QColor, QString>> palette = {
        {theme::defaultAccent(), QStringLiteral("أزرق")},
        {QColor(0x10, 0x7c, 0x10), QStringLiteral("أخضر")},
        {QColor(0x00, 0xb7, 0xc3), QStringLiteral("فيروزي")},
        {QColor(0xc2, 0x39, 0xb3), QStringLiteral("بنفسجي")},
        {QColor(0xe8, 0x11, 0x23), QStringLiteral("أحمر")},
        {QColor(0xff, 0x8c, 0x00), QStringLiteral("برتقالي")},
        {QColor(0x76, 0x76, 0x76), QStringLiteral("رمادي")},
        {QColor(0x4c, 0x4a, 0x48), QStringLiteral("فحمي")},
    };
    const QColor chosen = store_ ? QColor(store_->accentColor()) : QColor();
    for (const auto &entry : palette) {
        auto *swatch = new QPushButton(accents);
        swatch->setFixedSize(24, 24);
        swatch->setCheckable(true);
        swatch->setCursor(Qt::PointingHandCursor);
        swatch->setToolTip(entry.second);
        swatch->setAccessibleName(entry.second);
        swatch->setStyleSheet(QStringLiteral(
                                  "QPushButton { background: %1; border: 1px solid %2;"
                                  " border-radius: 12px; }"
                                  "QPushButton:checked { border: 3px solid %3; }")
                                  .arg(entry.first.name(), sakhr::ui::tokens::fieldBorder.name(),
                                       sakhr::ui::tokens::winText.name()));
        swatch->setProperty("accent", entry.first.name());
        accentGroup_->addButton(swatch);
        if (!chosen.isValid() ? entry.first == theme::defaultAccent()
                              : entry.first.name() == chosen.name())
            swatch->setChecked(true);
        accentLine->addWidget(swatch);
    }
    auto *custom = new QPushButton(QStringLiteral("لون آخر…"), accents);
    custom->setFont(theme::arabicFont(tokens::fontRowLabel));
    custom->setCursor(Qt::PointingHandCursor);
    accentLine->addWidget(custom);
    accentLine->addStretch(1);
    addWideRow(QStringLiteral("لون التمييز"),
               QStringLiteral("الصف المحدد والأزرار في الشريط والقوائم"), accents);

    addDivider();

    // ---- الخلفية ------------------------------------------------------------
    // The person's own picture, used where it is: nothing is copied, so moving
    // the file is the only way to break it, and the window then says which file
    // it cannot read instead of showing a black screen.
    auto *wallpapers = new QWidget(this);
    auto *wallpaperColumn = new QVBoxLayout(wallpapers);
    wallpaperColumn->setContentsMargins(0, 0, 0, tokens::rowPaddingV);
    wallpaperColumn->setSpacing(6);

    // The pictures the edition ships, one thumbnail each, built from whatever is
    // in data/wallpapers/: a picture added or removed there appears or disappears
    // here with no code change. Then the emblem and a file of the person's own.
    auto *shippedLine = new QHBoxLayout();
    shippedLine->setContentsMargins(0, 0, 0, 0);
    shippedLine->setSpacing(5);
    wallpaperGroup_ = new QButtonGroup(wallpapers);
    wallpaperGroup_->setExclusive(true);
    const QString current = store_ ? store_->wallpaperPath() : QString();
    for (const assets::Wallpaper &picture : assets::shippedWallpapers()) {
        auto *thumb = new QPushButton(wallpapers);
        thumb->setFixedSize(44, 26);
        thumb->setCheckable(true);
        thumb->setCursor(Qt::PointingHandCursor);
        thumb->setToolTip(picture.name);
        thumb->setAccessibleName(picture.name);
        QPixmap art(picture.path);
        if (!art.isNull()) {
            thumb->setIcon(QIcon(art.scaled(40, 22, Qt::KeepAspectRatioByExpanding,
                                            Qt::SmoothTransformation)));
            thumb->setIconSize(QSize(40, 22));
        }
        thumb->setStyleSheet(QStringLiteral(
                                 "QPushButton { background: %1; border: 1px solid %2;"
                                 " border-radius: 4px; }"
                                 "QPushButton:checked { border: 2px solid %3; }")
                                 .arg(sakhr::ui::tokens::fieldBg.name(), sakhr::ui::tokens::fieldBorder.name(),
                                      sakhr::ui::tokens::winText.name()));
        thumb->setProperty("wallpaper", picture.path);
        wallpaperGroup_->addButton(thumb);
        if (picture.path == current)
            thumb->setChecked(true);
        shippedLine->addWidget(thumb);
    }
    shippedLine->addStretch(1);
    if (shippedLine->count() > 1)
        wallpaperColumn->addLayout(shippedLine);

    auto *wallpaperLine = new QHBoxLayout();
    wallpaperLine->setContentsMargins(0, 0, 0, 0);
    wallpaperLine->setSpacing(6);
    wallpaperValue_ = text(QString(), tokens::fontRowLabel, tokens::rowLabel);
    wallpaperLine->addWidget(wallpaperValue_, 0, Qt::AlignVCenter);
    auto *pick = new QPushButton(QStringLiteral("اختيار صورة…"), wallpapers);
    pick->setFont(theme::arabicFont(tokens::fontRowLabel));
    pick->setCursor(Qt::PointingHandCursor);
    auto *reset = new QPushButton(QStringLiteral("صورة صخر"), wallpapers);
    reset->setFont(theme::arabicFont(tokens::fontRowLabel));
    reset->setCursor(Qt::PointingHandCursor);
    wallpaperLine->addWidget(pick);
    wallpaperLine->addWidget(reset);
    wallpaperLine->addStretch(1);
    wallpaperColumn->addLayout(wallpaperLine);

    addWideRow(QStringLiteral("الخلفية"),
               QStringLiteral("صورة من صور صخر، أو صورة من جهازك"), wallpapers);

    if (store_) {
        dark_->setOn(store_->darkMode());
        connect(dark_, &ToggleSwitch::toggled, store_, &SettingsStore::setDarkMode);
        connect(store_, &SettingsStore::darkModeChanged, this, [this](bool dark) {
            dark_->setOn(dark);
            syncState();
            applyTheme();
            emit appearanceChanged();
        });
        connect(accentGroup_, &QButtonGroup::buttonClicked, this,
                [this](QAbstractButton *button) {
                    const QString hex = button->property("accent").toString();
                    store_->setAccentColor(hex);
                    applyTheme();
                    emit appearanceChanged();
                });
        connect(custom, &QPushButton::clicked, this, [this]() {
            const QColor picked = QColorDialog::getColor(theme::accent(), this,
                                                         QStringLiteral("لون التمييز"));
            if (!picked.isValid())
                return;
            store_->setAccentColor(picked.name());
            for (QAbstractButton *button : accentGroup_->buttons())
                button->setChecked(button->property("accent").toString() == picked.name());
            applyTheme();
            emit appearanceChanged();
        });
        connect(pick, &QPushButton::clicked, this, [this]() {
            const QString start = store_->wallpaperPath().isEmpty()
                ? QDir::homePath()
                : store_->wallpaperPath();
            const QString file = QFileDialog::getOpenFileName(
                this, QStringLiteral("اختر صورة"), start,
                QStringLiteral("صور (*.png *.jpg *.jpeg *.bmp *.webp)"),
                nullptr, QFileDialog::DontUseNativeDialog);
            if (file.isEmpty())
                return;
            store_->setWallpaperPath(file);
            for (QAbstractButton *button : wallpaperGroup_->buttons())
                button->setChecked(false);
            wallpaperValue_->setText(wallpaperName());
        });
        connect(wallpaperGroup_, &QButtonGroup::buttonClicked, this,
                [this](QAbstractButton *button) {
                    store_->setWallpaperPath(button->property("wallpaper").toString());
                    wallpaperValue_->setText(wallpaperName());
                });
        connect(reset, &QPushButton::clicked, this, [this]() {
            store_->setWallpaperPath(QString());
            // The emblem is the default, so no thumbnail is the chosen one.
            for (QAbstractButton *button : wallpaperGroup_->buttons())
                button->setChecked(false);
            wallpaperValue_->setText(wallpaperName());
        });
    }

    connect(dark_, &ToggleSwitch::toggled, this, [this]() { syncState(); });
    syncState();
}

QString ColoursPage::darkState() const
{
    return dark_->isOn() ? QStringLiteral("داكن") : QStringLiteral("فاتح");
}

QString ColoursPage::wallpaperName() const
{
    if (!store_)
        return QStringLiteral("صورة صخر");
    const QString path = store_->wallpaperPath();
    if (path.isEmpty())
        return QStringLiteral("صورة صخر");
    const QString name = QFileInfo(path).fileName();
    if (!QFileInfo::exists(path))
        return QStringLiteral("%1 (غير موجود)").arg(name);
    return name;
}

void ColoursPage::applyTheme()
{
    if (!store_)
        return;
    theme::applyAppearance(store_->darkMode(), store_->accentColor());
}

void ColoursPage::syncState()
{
    darkState_->setText(darkState());
    wallpaperValue_->setText(wallpaperName());
}

// ---- GeneralPage ------------------------------------------------------------

GeneralPage::GeneralPage(SettingsStore *store, QWidget *parent)
    : SettingsPage(QStringLiteral("عام"), QStringLiteral("اللغة والأرقام والتقويم"), parent)
    , store_(store)
{
    addDivider();

    auto *language = text(QStringLiteral("العربية"), tokens::fontRowLabel, tokens::rowLabel);
    language->setWordWrap(false);
    addRow(QStringLiteral("اللغة"), QStringLiteral("لغة الواجهة"), language);

    addDivider();

    digits_ = new ToggleSwitch(this);
    addRow(QStringLiteral("أرقام عربية"), QString(), digits_);

    calendar_ = new ToggleSwitch(this);
    addRow(QStringLiteral("التقويم الهجري"), QString(), calendar_);

    addDivider();

    // A row with a description puts its switch on its own line, with the state
    // word beside it, exactly as المظهر does: the two pages are read one after
    // the other, and a switch that moves between them is a switch a person has
    // to look for. The two switches above have no description and stay inline.
    weak_ = new ToggleSwitch(this);
    weakState_ = text(QString(), tokens::fontToggleState, tokens::toggleState);
    weakState_->setWordWrap(false);
    addRow(QStringLiteral("وضع الأجهزة الضعيفة"),
           QStringLiteral("يوقف التأثيرات والشفافية"), nullptr);
    auto *weakLine = new QHBoxLayout();
    weakLine->setContentsMargins(0, 0, 0, tokens::rowPaddingV);
    weakLine->setSpacing(tokens::toggleGap);
    weakLine->addWidget(weak_, 0, Qt::AlignVCenter);
    weakLine->addWidget(weakState_, 0, Qt::AlignVCenter);
    weakLine->addStretch(1);
    column_->addLayout(weakLine);

    column_->addStretch(1);
    addNote(QStringLiteral("يظهر التغيير هنا في الواجهة فورًا، دون إعادة تشغيل."));

    if (store_) {
        digits_->setOn(store_->arabicDigits());
        calendar_->setOn(store_->hijriCalendar());
        weak_->setOn(store_->weakMode());
        connect(digits_, &ToggleSwitch::toggled, store_, &SettingsStore::setArabicDigits);
        connect(calendar_, &ToggleSwitch::toggled, store_, &SettingsStore::setHijriCalendar);
        connect(weak_, &ToggleSwitch::toggled, this, [this](bool on) {
            if (store_)
                store_->setWeakMode(on);
            if (weakState_)
                weakState_->setText(weakState());
        });
        if (weakState_)
            weakState_->setText(weakState());
    }
}

QString GeneralPage::weakState() const
{
    return weak_ && weak_->isOn() ? QStringLiteral("مفعّل") : QStringLiteral("متوقف");
}

// ---- AboutPage --------------------------------------------------------------

AboutPage::AboutPage(QWidget *parent)
    : SettingsPage(QStringLiteral("عن صخر"), QStringLiteral("مبني على Qt و libfm-qt"),
                   parent)
{
    addDivider();

    addFact(QStringLiteral("الإصدار"), QStringLiteral("0.1.0"));
    addFact(QStringLiteral("Qt"), QString::fromLatin1(qVersion()));
#ifdef SAKHR_LIBFM_QT_VERSION
    addFact(QStringLiteral("libfm-qt"), QString::fromLatin1(SAKHR_LIBFM_QT_VERSION));
#else
    addFact(QStringLiteral("libfm-qt"), QStringLiteral("غير مثبّت على الجهاز"));
#endif
    addFact(QStringLiteral("الترخيص"),
            QStringLiteral("MIT للواجهة، LGPL-2.1 لمحرك libfm-qt"));


    column_->addStretch(1);
    addNote(QStringLiteral("لا تُرسل أي قياسات أو بيانات من الجهاز."));
}

void AboutPage::addFact(const QString &label, const QString &value)
{
    auto *valueLabel = text(value, tokens::fontRowLabel, tokens::rowLabel);
    valueLabel->setWordWrap(false);
    addCompactRow(label, valueLabel);
    keys_.append(label);
    values_.insert(label, value);
}

QString AboutPage::value(const QString &key) const
{
    return values_.value(key);
}


// ---- ScreenPage -------------------------------------------------------------

ScreenPage::ScreenPage(QWidget *parent)
    : SettingsPage(QStringLiteral("الشاشة"), QStringLiteral("السطوع والدقة"), parent)
{
    addDivider();

    const QVector<sakhr::display::Backlight> devices = sakhr::display::backlights();
    if (!devices.isEmpty()) {
        device_ = sakhr::display::backlight();
        hasBacklight_ = device_.isValid();
    }

    if (hasBacklight_) {
        brightness_ = new TokenSlider(this);
        brightness_->setValue(device_.percent());
        brightnessValue_ = text(QStringLiteral("%1%").arg(device_.percent()),
                                tokens::fontRowLabel, tokens::rowLabel);
        brightnessValue_->setWordWrap(false);
        addRow(QStringLiteral("السطوع"), QStringLiteral("سطوع الشاشة"), brightnessValue_);
        auto *holder = new QHBoxLayout();
        holder->setContentsMargins(0, 0, 0, tokens::rowPaddingV);
        holder->addWidget(brightness_);
        column_->addLayout(holder);
        connect(brightness_, &TokenSlider::valueChanged, this, &ScreenPage::applyBrightness);
    } else {
        addRow(QStringLiteral("السطوع"), noBacklightText(), nullptr);
    }

    addDivider();

    outputs_ = sakhr::display::outputs();
    if (!outputs_.isEmpty())
        output_ = outputs_.first();

    if (hasOutputs()) {
        modes_ = new QComboBox(this);
        modes_->setLayoutDirection(Qt::RightToLeft);
        modes_->setFont(theme::arabicFont(tokens::fontRowLabel));
        modes_->setMinimumWidth(150);
        const sakhr::display::Mode current = output_.currentMode();
        for (int i = 0; i < output_.modes.size(); ++i) {
            const sakhr::display::Mode &mode = output_.modes.at(i);
            modes_->addItem(mode.label(), i);
            if (mode == current)
                modes_->setCurrentIndex(i);
        }
        addRow(QStringLiteral("الدقة"), QStringLiteral("الوضع الحالي"), modes_);
        connect(modes_, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
            applyMode(modes_->itemData(index).toInt());
        });
    } else {
        mode_ = text(sakhr::display::currentModeSummary(), tokens::fontRowLabel, tokens::rowLabel);
        mode_->setWordWrap(false);
        addRow(QStringLiteral("الدقة"), QStringLiteral("الوضع الحالي"), mode_);
    }

    column_->addStretch(1);
    if (hasOutputs())
        addNote(QStringLiteral("يُستعاد الوضع تلقائيًا بعد 15 ثانية إذا لم تؤكّده."));
    else
        addNote(QStringLiteral("يتطلب wlr-randr أو xrandr، وغير مثبَّت هنا."));
}

QString ScreenPage::deviceName() const
{
    return hasBacklight_ ? device_.name : QString();
}

int ScreenPage::brightnessPercent() const
{
    return brightness_ ? brightness_->value() : 0;
}

void ScreenPage::setBrightnessPercent(int percent)
{
    if (brightness_)
        brightness_->setValue(percent);
    else
        applyBrightness(percent);
}

void ScreenPage::applyBrightness(int percent)
{
    if (!hasBacklight_)
        return;
    if (!sakhr::display::setPercent(device_, percent))
        return;
    device_.current = qRound(device_.maximum * qBound(1, percent, 100) / 100.0);
    if (brightnessValue_)
        brightnessValue_->setText(QStringLiteral("%1%").arg(device_.percent()));
}

QString ScreenPage::modeSummary() const
{
    return mode_ ? mode_->text() : QString();
}

QString ScreenPage::noBacklightText() const
{
    return QStringLiteral("لا توجد شاشة على هذا الجهاز تقبل التحكم في السطوع من النظام.");
}


// ---- the mode change, with a way back ---------------------------------------

namespace {

// A countdown that restores the old mode by itself: if the person cannot see
// the dialog, or the app dies, the machine still comes back to a mode that
// worked. The watchdog is a detached shell, so it survives this process.
class ModeCountdown : public QDialog
{
public:
    ModeCountdown(const QString &newMode, const QString &oldMode, int seconds,
                  QWidget *parent = nullptr)
        : QDialog(parent)
        , seconds_(seconds)
    {
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setLayoutDirection(Qt::RightToLeft);
        setModal(true);

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(16, 14, 16, 14);
        outer->setSpacing(8);

        auto *title = new QLabel(QStringLiteral("الوضع الجديد: ") + newMode);
        title->setFont(theme::arabicFont(tokens::fontPaneTitle, QFont::DemiBold));
        outer->addWidget(title);

        countdown_ = new QLabel;
        countdown_->setFont(theme::arabicFont(tokens::fontRowDesc));
        outer->addWidget(countdown_);

        auto *row = new QHBoxLayout();
        auto *confirm = new QPushButton(QStringLiteral("نعم، أراها"));
        auto *revert = new QPushButton(QStringLiteral("استعادة ") + oldMode);
        confirm->setDefault(true);
        row->addWidget(confirm);
        row->addWidget(revert);
        outer->addLayout(row);

        connect(confirm, &QPushButton::clicked, this, &QDialog::accept);
        connect(revert, &QPushButton::clicked, this, &QDialog::reject);

        timer_ = new QTimer(this);
        timer_->setInterval(1000);
        connect(timer_, &QTimer::timeout, this, [this]() {
            --seconds_;
            updateCountdown();
            if (seconds_ <= 0)
                reject();
        });
        updateCountdown();
        timer_->start();
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath frame;
        frame.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), tokens::radiusWindow,
                             tokens::radiusWindow);
        painter.fillPath(frame, tokens::winBg);
        painter.setPen(QPen(tokens::winBorder, 1));
        painter.drawPath(frame);
    }

private:
    void updateCountdown()
    {
        countdown_->setText(QStringLiteral("يُستعاد تلقائيًا بعد %1 ثانية").arg(qMax(0, seconds_)));
    }

    int seconds_ = 15;
    QLabel *countdown_ = nullptr;
    QTimer *timer_ = nullptr;
};

} // namespace

bool ScreenPage::applyMode(int index, int seconds)
{
    lastModeError_.clear();
    if (!hasOutputs() || index < 0 || index >= output_.modes.size())
        return false;
    const sakhr::display::Mode target = output_.modes.at(index);
    const sakhr::display::Mode old = output_.currentMode();
    if (target == old)
        return true;

    // The watchdog: a detached shell that puts the old mode back unless a file
    // says the person could see the new one. It runs whether or not this
    // process is still alive.
    const QString ack = QDir::tempPath()
                        + QStringLiteral("/sakhr-mode-%1.ack").arg(QCoreApplication::applicationPid());
    QFile::remove(ack);
    const QString tool = sakhr::display::toolName();
    if (tool.isEmpty()) {
        lastModeError_ = QStringLiteral("لا توجد أداة للدقة على الجهاز");
        return false;
    }
    QStringList restoreArgs;
    if (tool.endsWith(QStringLiteral("wlr-randr"))) {
        restoreArgs << QStringLiteral("--output") << output_.name << QStringLiteral("--mode")
                    << QStringLiteral("%1x%2@%3Hz").arg(old.width).arg(old.height).arg(qRound(old.refresh));
    } else {
        restoreArgs << QStringLiteral("--output") << output_.name << QStringLiteral("--mode")
                    << old.argument();
        if (old.refresh > 0)
            restoreArgs << QStringLiteral("--rate") << QString::number(old.refresh, 'f', 2);
    }
    const QString script = QStringLiteral("sleep %1; [ -f '%2' ] || '%3' %4")
                               .arg(seconds + 5)
                               .arg(ack, tool, restoreArgs.join(QLatin1Char(' ')));
    QProcess::startDetached(QStringLiteral("/bin/sh"), {QStringLiteral("-c"), script});

    QString error;
    if (!sakhr::display::setMode(output_, target, &error)) {
        // A refused mode is reported, not swallowed.
        lastModeError_ = error;
        QFile::remove(ack);
        if (modes_) {
            const int currentIndex = modes_->findData(-1);
            Q_UNUSED(currentIndex);
            modes_->blockSignals(true);
            for (int i = 0; i < output_.modes.size(); ++i) {
                if (output_.modes.at(i) == old) {
                    modes_->setCurrentIndex(i);
                    break;
                }
            }
            modes_->blockSignals(false);
        }
        return false;
    }

    ModeCountdown dialog(target.label(), old.label(), seconds, this);
    const bool confirmed = dialog.exec() == QDialog::Accepted;
    QFile ackFile(ack);
    ackFile.open(QIODevice::WriteOnly);
    ackFile.close();
    if (!confirmed)
        sakhr::display::restoreMode(output_, old);
    return confirmed;
}

int ScreenPage::modeCount() const
{
    return output_.modes.size();
}

QString ScreenPage::outputName() const
{
    return output_.name;
}


// ---- NetworkPage ------------------------------------------------------------

namespace {

// The passphrase box, in the same frame as the rest of the shell. It is a
// dialog and not a row because a key typed into a page would sit there in the
// open, and because the page has no room for a field.
class WifiPasswordDialog : public QDialog
{
public:
    explicit WifiPasswordDialog(const QString &ssid, QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);
        setLayoutDirection(Qt::RightToLeft);
        setModal(true);

        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(16, 14, 16, 14);
        outer->setSpacing(8);

        auto *title = new QLabel(QStringLiteral("كلمة سر ") + ssid);
        title->setFont(theme::arabicFont(tokens::fontPaneTitle, QFont::DemiBold));
        outer->addWidget(title);

        field_ = new QLineEdit;
        field_->setEchoMode(QLineEdit::Password);
        field_->setLayoutDirection(Qt::LeftToRight);   // a key is not Arabic
        field_->setFont(theme::arabicFont(tokens::fontRowLabel));
        field_->setMinimumWidth(240);
        outer->addWidget(field_);

        auto *row = new QHBoxLayout();
        auto *connectButton = new QPushButton(QStringLiteral("اتصال"));
        auto *cancel = new QPushButton(QStringLiteral("إلغاء"));
        connectButton->setDefault(true);
        row->addWidget(connectButton);
        row->addWidget(cancel);
        outer->addLayout(row);

        connect(connectButton, &QPushButton::clicked, this, &QDialog::accept);
        connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
        connect(field_, &QLineEdit::returnPressed, this, &QDialog::accept);
    }

    QString passphrase() const { return field_->text(); }

    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        QPainterPath frame;
        frame.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), tokens::radiusWindow,
                             tokens::radiusWindow);
        painter.fillPath(frame, tokens::winBg);
        painter.setPen(QPen(tokens::winBorder, 1));
        painter.drawPath(frame);
    }

private:
    QLineEdit *field_ = nullptr;
};

} // namespace

NetworkPage::NetworkPage(QWidget *parent)
    : SettingsPage(QStringLiteral("الشبكة"), QStringLiteral("الواي فاي والكابل"), parent)
{
    addDivider();

    backendTool_ = sakhr::network::backendTool();
    networks_ = sakhr::network::wifiNetworks(&lastWifiError_);

    QString connected;
    for (const sakhr::network::WifiNetwork &network : networks_) {
        if (network.connected)
            connected = network.ssid;
    }

    if (!networks_.isEmpty()) {
        wifi_ = new QComboBox(this);
        wifi_->setLayoutDirection(Qt::RightToLeft);
        wifi_->setFont(theme::arabicFont(tokens::fontRowLabel));
        wifi_->setMinimumWidth(150);
        for (int i = 0; i < networks_.size(); ++i) {
            const sakhr::network::WifiNetwork &network = networks_.at(i);
            wifi_->addItem(QStringLiteral("%1 · %2%").arg(network.ssid).arg(network.signal), i);
            if (network.connected)
                wifi_->setCurrentIndex(i);
        }
        QHBoxLayout *row = addRow(QStringLiteral("الواي فاي"),
                                  connected.isEmpty() ? QStringLiteral("اختر شبكة للاتصال")
                                                      : QStringLiteral("متصل بـ ") + connected,
                                  wifi_);
        // The description label is the line the page rewrites when the manager
        // refuses a network: the person sees the refusal where they asked.
        auto *words = qobject_cast<QVBoxLayout *>(row->itemAt(0)->layout());
        if (words && words->count() > 1)
            wifiState_ = qobject_cast<QLabel *>(words->itemAt(1)->widget());
        connect(wifi_, QOverload<int>::of(&QComboBox::activated), this, [this](int index) {
            if (index < 0 || index >= networks_.size())
                return;
            const sakhr::network::WifiNetwork network = networks_.at(index);
            QString passphrase;
            if (network.secure) {
                WifiPasswordDialog dialog(network.ssid, this);
                if (dialog.exec() != QDialog::Accepted) {
                    syncCombo();
                    return;
                }
                passphrase = dialog.passphrase();
            }
            join(index, passphrase);
        });
    } else {
        addRow(QStringLiteral("الواي فاي"),
               lastWifiError_.isEmpty() ? QStringLiteral("لا توجد شبكة ظاهرة") : lastWifiError_,
               nullptr);
    }

    addDivider();

    // The cable: what the kernel says, no manager needed.
    bool wired = false;
    for (const sakhr::network::Interface &interface : sakhr::network::interfaces()) {
        if (interface.wireless)
            continue;
        wired = true;
        QString value = interface.state();
        if (!interface.address.isEmpty())
            value += QStringLiteral(" · ") + interface.address;
        auto *label = text(value, tokens::fontRowLabel, tokens::rowLabel);
        label->setWordWrap(false);
        addCompactRow(interface.name, label);
        interfaceLines_.append(interface.name + QStringLiteral(": ") + value);
    }
    if (!wired)
        addRow(QStringLiteral("الكابل"), QStringLiteral("لا يوجد كابل موصول"), nullptr);

    addDivider();

    airplane_ = new ToggleSwitch(this);
    airplaneNote_ = text(QStringLiteral("يقفل الواي فاي والبلوتوث"), tokens::fontRowDesc,
                         tokens::rowDesc);
    airplaneNote_->setWordWrap(false);
    addRow(QStringLiteral("وضع الطيران"), QString(), nullptr);
    auto *airplaneLine = new QHBoxLayout();
    airplaneLine->setContentsMargins(0, 0, 0, tokens::rowPaddingV);
    airplaneLine->setSpacing(tokens::toggleGap);
    airplaneLine->addWidget(airplane_, 0, Qt::AlignVCenter);
    airplaneLine->addWidget(airplaneNote_, 0, Qt::AlignVCenter);
    airplaneLine->addStretch(1);
    column_->addLayout(airplaneLine);

    // Reading the radios needs no daemon; if the machine has none, the row says
    // so instead of offering a switch that does nothing.
    const QVector<sakhr::network::Radio> found = sakhr::network::radios();
    if (found.isEmpty()) {
        airplane_->setEnabled(false);
        airplaneNote_->setText(QStringLiteral("لا يوجد راديو على هذا الجهاز"));
    } else {
        airplane_->setOn(sakhr::network::airplaneMode());
        airplane_->setEnabled(true);
        connect(airplane_, &ToggleSwitch::toggled, this, [this](bool on) {
            if (reverting_)
                return;
            if (setAirplane(on))
                return;
            // The switch goes back to what the machine actually is, and the
            // refusal is on the row in the machine's own words.
            reverting_ = true;
            airplane_->setOn(!on);
            reverting_ = false;
            if (airplaneNote_)
                airplaneNote_->setText(lastWifiError_);
        });
    }

    addDivider();
    addRow(QStringLiteral("البروكسي"),
           QStringLiteral("عنوان الخادم والاستثناءات، لم يُنجز بعد"), nullptr);

    column_->addStretch(1);

    if (backendTool_ == QLatin1String("nmcli"))
        addNote(QStringLiteral("الشبكات من NetworkManager، والطيران من rfkill."));
    else if (backendTool_.isEmpty())
        addNote(QStringLiteral("يتطلب NetworkManager (nmcli) لعرض شبكات الواي فاي."));
    else
        addNote(QStringLiteral("لديك %1، ولم يُوصل بالصفحة بعد.").arg(backendTool_));
}

void NetworkPage::syncCombo()
{
    if (!wifi_)
        return;
    for (int i = 0; i < networks_.size(); ++i) {
        if (networks_.at(i).connected) {
            wifi_->setCurrentIndex(i);
            return;
        }
    }
}

QString NetworkPage::wifiSummary() const
{
    if (networks_.isEmpty())
        return lastWifiError_;
    QString connected;
    for (const sakhr::network::WifiNetwork &network : networks_) {
        if (network.connected)
            connected = network.ssid;
    }
    // The count is a phrase, not a numeral in front of a fixed noun: «شبكة
    // واحدة», «شبكتان», «3 شبكات», «11 شبكة». The forms are the nominative
    // ones because the phrase is a subject here.
    const sakhr::arabic::Counted networkForms{
        QStringLiteral("شبكة واحدة"), QStringLiteral("شبكتان"), QStringLiteral("شبكات"),
        QStringLiteral("شبكة"), QStringLiteral("شبكة")};
    return connected.isEmpty() ? sakhr::arabic::counted(networks_.size(), networkForms)
                               : QStringLiteral("متصل بـ ") + connected;
}

bool NetworkPage::join(int index, const QString &passphrase)
{
    if (index < 0 || index >= networks_.size()) {
        lastWifiError_ = QStringLiteral("لا توجد شبكة بهذا الرقم.");
        return false;
    }
    const sakhr::network::WifiNetwork network = networks_.at(index);
    QString error;
    if (!sakhr::network::connectWifi(network, passphrase, &error)) {
        lastWifiError_ = error;
        if (wifiState_)
            wifiState_->setText(error);
        syncCombo();
        return false;
    }
    lastWifiError_.clear();
    for (sakhr::network::WifiNetwork &entry : networks_)
        entry.connected = entry.ssid == network.ssid;
    if (wifiState_)
        wifiState_->setText(QStringLiteral("متصل بـ ") + network.ssid);
    return true;
}

bool NetworkPage::airplane() const
{
    return sakhr::network::airplaneMode();
}

bool NetworkPage::setAirplane(bool on)
{
    QString error;
    if (!sakhr::network::setAirplaneMode(on, &error)) {
        lastWifiError_ = error;
        return false;
    }
    if (wifi_)
        wifi_->setEnabled(!on);
    return true;
}


// ---- AccountPage ------------------------------------------------------------

namespace {

// The system's own answer for who is logged in: the login name and the full
// name that lives in the account's passwd entry.
struct PasswdFacts
{
    QString login;
    QString fullName;
};

PasswdFacts passwdFacts()
{
    PasswdFacts facts;
    const struct passwd *entry = ::getpwuid(::getuid());
    if (!entry)
        return facts;
    facts.login = QString::fromLocal8Bit(entry->pw_name);
    facts.fullName = QString::fromLocal8Bit(entry->pw_gecos).section(QLatin1Char(','), 0, 0);
    return facts;
}

} // namespace

AccountPage::AccountPage(SettingsStore *store, QWidget *parent)
    : SettingsPage(QStringLiteral("الحساب"), QStringLiteral("حساب محلي"), parent)
    , store_(store)
{
    const PasswdFacts facts = passwdFacts();
    login_ = facts.login;

    addDivider();

    name_ = new QLineEdit(this);
    // The window is RTL, and so is this field: an Arabic name has to type and
    // read the way it is written, with the cursor starting at the right.
    name_->setLayoutDirection(Qt::RightToLeft);
    name_->setAlignment(Qt::AlignRight | Qt::AlignAbsolute);
    name_->setFont(theme::arabicFont(tokens::fontRowLabel));
    name_->setMinimumWidth(160);
    const QString stored = store_ ? store_->displayName() : QString();
    name_->setText(stored.isEmpty() ? facts.fullName : stored);
    name_->setPlaceholderText(facts.fullName.isEmpty() ? QStringLiteral("اكتب اسمك")
                                                       : facts.fullName);
    // The name is stored and nothing shows it yet: there is no lock screen and
    // the start menu's greeting does not read it. A field that takes a name and
    // puts it nowhere teaches a person that the window does not work, so it is
    // off until there is something to show it in.
    name_->setEnabled(false);
    name_->setToolTip(QStringLiteral("لا يوجد مكان يظهر فيه الاسم بعد"));
    addRow(QStringLiteral("الاسم"), QStringLiteral("لم يُعرض في أي مكان بعد"), name_);
    connect(name_, &QLineEdit::editingFinished, this, [this]() { setNameText(name_->text()); });

    addDivider();

    auto *loginValue = text(login_.isEmpty() ? QStringLiteral("غير معروف") : login_,
                            tokens::fontRowLabel, tokens::rowLabel);
    loginValue->setWordWrap(false);
    addCompactRow(QStringLiteral("اسم الحساب"), loginValue);

    const QString face = QDir::homePath() + QStringLiteral("/.face");
    picture_ = QFileInfo::exists(face) ? QStringLiteral("توجد صورة") : QStringLiteral("لا توجد صورة");
    auto *pictureValue = text(picture_, tokens::fontRowLabel, tokens::rowLabel);
    pictureValue->setWordWrap(false);
    addCompactRow(QStringLiteral("الصورة"), pictureValue);

    addDivider();

    addRow(QStringLiteral("كلمة السر"),
           QStringLiteral("يسأل عنها النظام بنفسه، ولا تحتفظ بها هذه الصفحة"), nullptr);
    addRow(QStringLiteral("الدخول التلقائي"),
           QStringLiteral("يتطلب إعداد مدير الدخول، ولم يُنجز بعد"), nullptr);

    column_->addStretch(1);
    addNote(QStringLiteral("سيُفعَّل الاسم عند توفر شاشة القفل، لأنها أول ما يعرضه. "
                           "لا يوجد حساب سحابي ولا مزامنة."));
}

QString AccountPage::nameText() const
{
    return name_ ? name_->text() : QString();
}

void AccountPage::setNameText(const QString &name)
{
    // Only the ends are trimmed: the spaces inside a name, and every letter of
    // it, are the person's.
    const QString cleaned = name.trimmed();
    if (name_ && name_->text() != cleaned)
        name_->setText(cleaned);
    if (store_)
        store_->setDisplayName(cleaned);
}


// ---- PanelPage --------------------------------------------------------------

PanelPage::PanelPage(SettingsStore *store, QWidget *parent)
    : SettingsPage(QStringLiteral("الشريط"), QStringLiteral("أزرار الشريط"), parent)
    , store_(store)
{
    addDivider();

    // The list is the machine's own desktop entries, so it offers what is
    // installed and nothing else; the first choice is no button at all.
    programs_ = sakhr::programs::installed();
    const QStringList labels{QStringLiteral("الزر الأول"), QStringLiteral("الزر الثاني")};
    for (int slot = 0; slot < labels.size(); ++slot) {
        auto *picker = new QComboBox(this);
        picker->setLayoutDirection(Qt::RightToLeft);
        picker->setFont(theme::arabicFont(tokens::fontRowLabel));
        picker->setMinimumWidth(160);
        picker->addItem(QStringLiteral("فارغ"), QString());
        for (const sakhr::programs::Program &program : programs_)
            picker->addItem(program.name, program.command);
        const QString current = store_ ? store_->pinnedCommand(slot) : QString();
        const int found = picker->findData(current);
        picker->setCurrentIndex(found >= 0 ? found : 0);
        addRow(labels.at(slot), QStringLiteral("ما يفتحه الزر في الشريط"), picker);
        pinned_.append(picker);
        connect(picker, QOverload<int>::of(&QComboBox::activated), this, [this, slot, picker](int i) {
            setPinnedChoice(slot, picker->itemData(i).toString());
        });
    }

    column_->addStretch(1);
    addNote(QStringLiteral("يقرأ الشريط الزرين فورًا، دون إعادة تشغيل."));
}

QComboBox *PanelPage::pinnedSlot(int index) const
{
    return index >= 0 && index < pinned_.size() ? pinned_.at(index) : nullptr;
}

QString PanelPage::pinnedChoice(int index) const
{
    QComboBox *picker = pinnedSlot(index);
    return picker ? picker->currentData().toString() : QString();
}

void PanelPage::setPinnedChoice(int index, const QString &command)
{
    QComboBox *picker = pinnedSlot(index);
    if (picker) {
        const int found = picker->findData(command);
        picker->setCurrentIndex(found >= 0 ? found : 0);
    }
    if (store_)
        store_->setPinnedCommand(index, command);
}

// ---- StubPage ---------------------------------------------------------------

namespace {

// The words a row reads as. One entry per row the shell's table can own; a row
// without words is a row this page cannot describe, and the check in the
// selftest fails rather than the page inventing a sentence.
QString actionWords(const QString &id)
{
    if (id == QLatin1String("win"))
        return QStringLiteral("تفتح قائمة صخر");
    if (id == QLatin1String("win-e"))
        return QStringLiteral("تفتح الملفات");
    if (id == QLatin1String("win-l"))
        return QStringLiteral("تقفل الجلسة");
    if (id == QLatin1String("win-s"))
        return QStringLiteral("تودّي الكتابة لخانة البحث");
    if (id == QLatin1String("win-i"))
        return QStringLiteral("تفتح الإعدادات");
    if (id == QLatin1String("win-a"))
        return QStringLiteral("تفتح الإعدادات السريعة");
    if (id == QLatin1String("win-x"))
        return QStringLiteral("تفتح قائمة الأدوات");
    if (id == QLatin1String("win-1..9"))
        return QStringLiteral("تفتح المهمة المثبتة في المكان ده");
    if (id == QLatin1String("ctrl-shift-esc"))
        return QStringLiteral("تفتح مدير المهام");
    if (id == QLatin1String("print"))
        return QStringLiteral("تاخد صورة للشاشة");
    if (id == QLatin1String("lang-win-space"))
        return QStringLiteral("تغيّر لغة الكتابة");
    return QString();
}

// A key combination is a Latin run inside an Arabic line.
QString keysFor(const QString &keys)
{
    return QStringLiteral("\u202A") + keys + QStringLiteral("\u202C");
}

} // namespace

ShortcutsPage::ShortcutsPage(QWidget *parent)
    : SettingsPage(QStringLiteral("الاختصارات"),
                   QStringLiteral("اللي جلسة صخر بتربطه فعلاً، مش اللي التطبيقات بتربطه لنفسها."),
                   parent)
{
    addDivider();
    // Two groups, the ones that work first: a person opening this page should see
    // what they can use before they see what they cannot. The table is read once
    // and split, so the page still lists exactly what the shell binds.
    const QVector<sakhr::Shortcut> owned = sakhr::Shortcuts::owned();
    const auto addShortcutRow = [this](const sakhr::Shortcut &shortcut) {
        const QString words = actionWords(shortcut.id);
        if (words.isEmpty())
            return false; // a row this page has no words for is not shown at all
        auto *value = text(words, tokens::fontRowDesc, tokens::rowDesc);
        value->setWordWrap(false);
        value->setAlignment(sakhr::ui::rightMiddle());
        auto *keys = text(keysFor(shortcut.keys), tokens::fontRowLabel, tokens::rowLabel,
                          QFont::DemiBold);
        keys->setWordWrap(false);
        auto *row = new QHBoxLayout();
        row->setContentsMargins(0, 2, 0, 2);
        row->setSpacing(tokens::toggleGap);
        // The words are the row's label and sit on the right, where an Arabic row
        // starts; the keys are its value and sit on the left, like every other
        // page's control.
        row->addWidget(value, 1);
        row->addWidget(keys, 0, Qt::AlignVCenter);
        column_->addLayout(row);
        listed_.append(shortcut.id);
        return true;
    };

    for (const sakhr::Shortcut &shortcut : owned)
        if (shortcut.state != QLatin1String("stub"))
            addShortcutRow(shortcut);

    bool headed = false;
    for (const sakhr::Shortcut &shortcut : owned) {
        if (shortcut.state != QLatin1String("stub"))
            continue;
        if (!headed) {
            column_->addSpacing(tokens::rowPaddingV);
            addDivider();
            auto *heading = text(QStringLiteral("لسه مش متبني"), tokens::fontRowDesc,
                                 tokens::rowDesc, QFont::DemiBold);
            heading->setAlignment(sakhr::ui::rightMiddle());
            column_->addWidget(heading);
            headed = true;
        }
        addShortcutRow(shortcut);
    }
    column_->addStretch(1);

}

StubPage::StubPage(const QString &title, const QString &subtitle, const QString &what,
                   QWidget *parent)
    : SettingsPage(title, subtitle, parent)
{
    addDivider();
    column_->addSpacing(tokens::rowPaddingV);
    auto *paragraph = text(what, tokens::fontRowDesc, tokens::rowDesc);
    paragraph->setWordWrap(true);
    paragraph->setMinimumSize(1, 1);
    column_->addWidget(paragraph);
    column_->addStretch(1);
    addNote(QStringLiteral("هذه الصفحة فارغة بعد، وما هو مكتوب أعلاه هو ما ستأخذه."));
}

} // namespace sakhr::settings
