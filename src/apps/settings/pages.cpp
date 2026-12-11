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
             QFont::Weight weight = QFont::Normal)
{
    auto *label = new QLabel(content);
    label->setFont(theme::arabicFont(pixelSize, weight));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, colour);
    label->setPalette(palette);
    label->setAlignment(Qt::AlignRight | Qt::AlignTop);
    label->setWordWrap(true);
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

void SettingsPage::addNote(const QString &message)
{
    auto *note = text(message, tokens::fontNote, tokens::noteText);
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
    auto *animationRow = addRow(QStringLiteral("الأنيميشن"),
                                QStringLiteral("حركة النوافذ والقوائم"), animation_);
    animationRow->insertWidget(animationRow->count() - 1, animationState_, 0, Qt::AlignVCenter);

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
    addRow(QStringLiteral("أرقام عربية"), QStringLiteral("١٢٣ بدل 123"), digits_);

    calendar_ = new ToggleSwitch(this);
    addRow(QStringLiteral("التقويم الهجري"), QStringLiteral("التاريخ في البانل"), calendar_);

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
    addFact(QStringLiteral("التوزيعة"), QStringLiteral("AntarLinuxOS"));

    column_->addStretch(1);
    addNote(QStringLiteral("مفيش قياسات ولا بيانات بتتبعت من الجهاز."));
}

void AboutPage::addFact(const QString &label, const QString &value)
{
    auto *valueLabel = text(value, tokens::fontRowLabel, tokens::rowLabel);
    valueLabel->setWordWrap(false);
    addRow(label, QString(), valueLabel);
    keys_.append(label);
    values_.insert(label, value);
}

QString AboutPage::value(const QString &key) const
{
    return values_.value(key);
}

// ---- StubPage ---------------------------------------------------------------

StubPage::StubPage(const QString &title, const QString &subtitle, const QString &what,
                   QWidget *parent)
    : SettingsPage(title, subtitle, parent)
{
    addDivider();
    column_->addSpacing(tokens::rowPaddingV);
    column_->addWidget(text(what, tokens::fontRowDesc, tokens::rowDesc));
    column_->addStretch(1);
    addNote(QStringLiteral("الصفحة دي لسه فاضية، واللي مكتوب فوق هو اللي هتاخده."));
}

} // namespace sakhr::settings
