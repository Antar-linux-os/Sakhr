#include "quicksettings/quicksettings.h"

#include <QCheckBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QSignalBlocker>
#include <QStyle>
#include <QPropertyAnimation>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

#include "core/glyphs.h"
#include "core/settingsstore.h"
#include "core/systemstate.h"
#include "core/theme.h"

namespace sakhr {
namespace {

constexpr int kPopupWidth = 330;
// 292 was the popup's own height before the sound row: the mute switch and the
// mixer's answer needed one more line, so the card is 32 px taller.
constexpr int kPopupHeight = 324;
constexpr int kEffectsDurationMs = 140;
constexpr int kHandleSize = 14;
constexpr int kGrooveHeight = 4;

// Qt's stylesheet slider always fills from the left, whatever the layout
// direction, which reads backwards in an RTL interface: the filled part has to
// grow from the right. So the slider paints itself. The value and the mouse
// handling stay QSlider's, and QSlider already maps clicks right-to-left for an
// RTL widget, so painting and input agree.
class MirroredSlider : public QSlider
{
public:
    explicit MirroredSlider(QWidget *parent = nullptr)
        : QSlider(Qt::Horizontal, parent)
    {
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(18);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const int grooveY = (height() - kGrooveHeight) / 2;
        const int usable = qMax(0, width() - kHandleSize);

        const QColor groove = isEnabled() ? QColor(58, 62, 68) : QColor(43, 46, 50);
        const QColor filled = isEnabled() ? QColor(168, 176, 184) : QColor(96, 102, 108);
        const QColor handle = isEnabled() ? QColor(230, 230, 230) : QColor(124, 130, 136);

        painter.setPen(Qt::NoPen);
        painter.setBrush(groove);
        painter.drawRoundedRect(QRectF(0, grooveY, width(), kGrooveHeight), 2, 2);

        // upsideDown: the minimum sits at the right edge.
        const int handleX = QStyle::sliderPositionFromValue(minimum(), maximum(), value(), usable, true);
        const int fillStart = handleX + kHandleSize;
        if (fillStart < width()) {
            painter.setBrush(filled);
            painter.drawRoundedRect(QRectF(fillStart, grooveY, width() - fillStart, kGrooveHeight), 2, 2);
        }

        painter.setBrush(handle);
        painter.drawEllipse(QRectF(handleX, (height() - kHandleSize) / 2.0, kHandleSize, kHandleSize));
    }
};

} // namespace

QuickSettings::QuickSettings(SettingsStore *settings, QWidget *parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint)
    , m_settings(settings)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setLayoutDirection(Qt::RightToLeft);
    setFixedSize(kPopupWidth, kPopupHeight);
    buildUi();
    refreshStyle();
    syncFromSettings();
}

void QuickSettings::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    m_body = new QWidget(this);
    m_body->setObjectName(QStringLiteral("qs"));
    outer->addWidget(m_body);

    auto *column = new QVBoxLayout(m_body);
    column->setContentsMargins(14, 12, 14, 12);
    column->setSpacing(10);

    auto *title = new QLabel(QStringLiteral("الإعدادات السريعة"), m_body);
    title->setFont(theme::arabicFont(14, QFont::DemiBold));
    column->addWidget(title);

    m_effects = new QCheckBox(QStringLiteral("التأثيرات"), m_body);
    m_weak = new QCheckBox(QStringLiteral("وضع الأجهزة الضعيفة"), m_body);
    column->addWidget(m_effects);
    column->addWidget(m_weak);

    auto *transparencyRow = new QHBoxLayout();
    auto *transparencyLabel = new QLabel(QStringLiteral("الشفافية"), m_body);
    transparencyLabel->setFont(theme::arabicFont(12));
    m_transparency = new MirroredSlider(m_body);
    m_transparency->setRange(0, 100);
    m_transparencyValue = new QLabel(QStringLiteral("0%"), m_body);
    m_transparencyValue->setFont(theme::arabicFont(12));
    transparencyRow->addWidget(transparencyLabel);
    transparencyRow->addWidget(m_transparency, 1);
    transparencyRow->addWidget(m_transparencyValue);
    column->addLayout(transparencyRow);

    auto *separator = new QFrame(m_body);
    separator->setFrameShape(QFrame::HLine);
    separator->setStyleSheet(QStringLiteral("color:#33373c;"));
    column->addWidget(separator);

    auto *volumeRow = new QHBoxLayout();
    auto *volumeIcon = new QLabel(m_body);
    volumeIcon->setPixmap(makeGlyphIcon(Glyph::Volume, 18, theme::trayIcon()).pixmap(18, 18));
    m_volume = new MirroredSlider(m_body);
    m_volume->setRange(0, 100);
    m_volume->setValue(40);
    m_volume->setToolTip(QStringLiteral("الصوت"));
    volumeRow->addWidget(volumeIcon);
    volumeRow->addWidget(m_volume, 1);
    column->addLayout(volumeRow);

    auto *soundRow = new QHBoxLayout();
    m_mute = new QCheckBox(QStringLiteral("كتم"), m_body);
    m_volumeState = new QLabel(m_body);
    m_volumeState->setFont(theme::arabicFont(9.5));
    soundRow->addWidget(m_mute);
    soundRow->addStretch(1);
    soundRow->addWidget(m_volumeState);
    column->addLayout(soundRow);

    // The slider writes on a short delay: dragging it would otherwise start one
    // mixer process per pixel.
    m_volumeApply = new QTimer(this);
    m_volumeApply->setSingleShot(true);
    m_volumeApply->setInterval(250);
    connect(m_volumeApply, &QTimer::timeout, this, [this]() {
        applyVolume(m_volume->value());
    });
    connect(m_volume, &QSlider::valueChanged, this, [this](int) { m_volumeApply->start(); });
    connect(m_mute, &QCheckBox::toggled, this, [this](bool checked) { applyMute(checked); });

    // While the popup is open the mixer is asked every two seconds, so a change
    // made with the keyboard's volume keys, or by another program, shows up here
    // instead of leaving the slider lying about the real state.
    m_volumePoll = new QTimer(this);
    m_volumePoll->setInterval(2000);
    connect(m_volumePoll, &QTimer::timeout, this, &QuickSettings::syncFromSystem);

    connect(m_effects, &QCheckBox::toggled, this, [this](bool checked) {
        m_settings->setEffectsEnabled(checked);
    });
    connect(m_weak, &QCheckBox::toggled, this, [this](bool checked) {
        m_settings->setWeakMode(checked);
        syncFromSettings();
    });
    connect(m_transparency, &QSlider::valueChanged, this, [this](int value) {
        m_settings->setTransparencyPercent(value);
        m_transparencyValue->setText(QStringLiteral("%1%").arg(value));
    });

    // A value changed anywhere else (the Settings app later, or the file by
    // hand) still shows up here.
    connect(m_settings, &SettingsStore::weakModeChanged, this, &QuickSettings::syncFromSettings);
    connect(m_settings, &SettingsStore::transparencyPercentChanged, this, &QuickSettings::syncFromSettings);
    connect(m_settings, &SettingsStore::effectsEnabledChanged, this, &QuickSettings::syncFromSettings);
}

void QuickSettings::refreshStyle()
{
    m_body->setStyleSheet(QStringLiteral(
        "#qs { background: #232528; border: 1px solid #373a3f; border-radius: 8px; }"
        "QLabel { color: #d3d7db; }"
        "QCheckBox { color: #d3d7db; spacing: 9px; }"
        "QCheckBox::indicator { width: 42px; height: 22px; border-radius: 11px;"
        "                       background: #b3b8be; }"
        "QCheckBox::indicator:checked { background: #4a4f55; }"
        "QCheckBox::indicator:disabled { background: #2b2e32; }"));
}

void QuickSettings::syncFromSystem()
{
    const TrayState state = SystemState::read();
    const QSignalBlocker blockVolume(m_volume);
    const QSignalBlocker blockMute(m_mute);

    // No mixer at all is a different sentence from a mixer that cannot tell us
    // the level, and both are different from "muted". The line says which.
    if (!SystemState::mixerAvailable()) {
        m_volume->setEnabled(false);
        m_mute->setEnabled(false);
        m_volumeState->setText(QStringLiteral("الصوت غير متاح"));
        qWarning("sakhr-shell: no mixer tool on this machine (wpctl, pactl)");
        return;
    }
    if (!state.knownVolume) {
        // A machine with no sound card has a mixer that answers nothing. That is
        // not a crash and must not read like one: the panel says the sound is
        // unavailable, the slider is off, and the mixer's own words go to the log
        // where someone looking for a fault will find them.
        m_volume->setEnabled(false);
        m_mute->setEnabled(true);
        m_mute->setChecked(state.muted);
        m_volumeState->setText(QStringLiteral("الصوت غير متاح"));
        qWarning("sakhr-shell: the mixer is installed but reports no level; "
                 "the machine probably has no sound card");
        return;
    }
    m_volume->setEnabled(true);
    m_mute->setEnabled(true);
    if (!m_volumeApply->isActive())
        m_volume->setValue(state.volume);
    m_mute->setChecked(state.muted);
    m_volumeState->setText(state.muted ? QStringLiteral("مكتوم")
                                       : QStringLiteral("%1%").arg(state.volume));
}

void QuickSettings::applyVolume(int percent)
{
    if (!SystemState::setVolume(percent)) {
        m_volumeState->setText(QStringLiteral("الخلاط رفض التغيير"));
        return;
    }
    syncFromSystem();
}

void QuickSettings::applyMute(bool muted)
{
    if (!SystemState::setMuted(muted)) {
        m_volumeState->setText(QStringLiteral("الخلاط رفض التغيير"));
        return;
    }
    syncFromSystem();
}

void QuickSettings::hideEvent(QHideEvent *event)
{
    if (m_volumePoll)
        m_volumePoll->stop();
    QWidget::hideEvent(event);
}

void QuickSettings::syncFromSettings()
{
    const bool weak = m_settings->weakMode();

    const QSignalBlocker blockEffects(m_effects);
    const QSignalBlocker blockWeak(m_weak);
    const QSignalBlocker blockTransparency(m_transparency);

    m_weak->setChecked(weak);
    // Weak mode owns the other two: it turns animation off and makes the
    // surfaces solid, so the controls that would undo that are not offered.
    m_effects->setChecked(m_settings->effectsEnabled());
    m_effects->setEnabled(!weak);

    m_transparency->setValue(m_settings->transparencyPercent());
    m_transparency->setEnabled(!weak);
    m_transparencyValue->setText(QStringLiteral("%1%").arg(m_settings->transparencyPercent()));

    refreshStyle();
}

void QuickSettings::popUp(const QRect &panelGeometry, bool animated)
{
    syncFromSettings();
    syncFromSystem();
    m_volumePoll->start();

    const int x = panelGeometry.left() + 14;
    const int y = panelGeometry.top() - height() - 6;
    move(x, y);

    if (animated && m_settings->effectsEnabled()) {
        setWindowOpacity(0.0);
        show();
        auto *fade = new QPropertyAnimation(this, "windowOpacity", this);
        fade->setDuration(kEffectsDurationMs);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->start(QAbstractAnimation::DeleteWhenStopped);
    } else {
        setWindowOpacity(1.0);
        show();
    }
}

void QuickSettings::setCaptureMode(bool on)
{
    if (on)
        setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
}

} // namespace sakhr
