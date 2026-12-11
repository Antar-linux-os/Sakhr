#include "pages.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>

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
    label->setAlignment(Qt::AlignRight | Qt::AlignTop);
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
    addRow(QStringLiteral("الأنيميشن"), QStringLiteral("حركة النوافذ والقوائم"), nullptr);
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
    addNote(QStringLiteral("للأجهزة الضعيفة: أوقف الأنيميشن واجعل الشفافية بدون."));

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

    weak_ = new ToggleSwitch(this);
    addRow(QStringLiteral("وضع الأجهزة الضعيفة"),
           QStringLiteral("يوقف الأنيميشن والشفافية"), weak_);

    column_->addStretch(1);

    if (store_) {
        digits_->setOn(store_->arabicDigits());
        calendar_->setOn(store_->hijriCalendar());
        weak_->setOn(store_->weakMode());
        connect(digits_, &ToggleSwitch::toggled, store_, &SettingsStore::setArabicDigits);
        connect(calendar_, &ToggleSwitch::toggled, store_, &SettingsStore::setHijriCalendar);
        connect(weak_, &ToggleSwitch::toggled, store_, &SettingsStore::setWeakMode);
    }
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
    addNote(QStringLiteral("مفيش قياسات ولا بيانات بتتبعت من الجهاز."));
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

    mode_ = text(sakhr::display::currentModeSummary(), tokens::fontRowLabel, tokens::rowLabel);
    mode_->setWordWrap(false);
    addRow(QStringLiteral("الدقة"), QStringLiteral("الوضع الحالي"), mode_);

    column_->addStretch(1);
    addNote(QStringLiteral("تغيير الدقة محتاج wlr-randr أو xrandr، ومش مثبّت هنا."));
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
    return QStringLiteral("مفيش شاشة على الجهاز ده بتقبل التحكم في السطوع من النظام.");
}

// ---- StubPage ---------------------------------------------------------------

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
    addNote(QStringLiteral("الصفحة دي لسه فاضية، واللي مكتوب فوق هو اللي هتاخده."));
}

} // namespace sakhr::settings
