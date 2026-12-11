#include "startmenu/startmenu.h"

#include <QCoreApplication>
#include <QEnterEvent>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QVBoxLayout>

#include <functional>
#include <utility>

#include "core/glyphs.h"
#include "core/settingsstore.h"
#include "core/theme.h"

namespace sakhr {
namespace {

constexpr int kMenuWidth = 384;
constexpr int kMenuHeight = 330;
constexpr int kEffectsDurationMs = 160;

// A menu row: label, glyph, and a hover wash. A plain widget, so the shell keeps
// its own look instead of a platform button.
class ClickableRow : public QWidget
{
public:
    ClickableRow(const QString &label, Glyph glyph, std::function<void()> onClick, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_label(label)
        , m_glyph(glyph)
        , m_onClick(std::move(onClick))
    {
        setFixedHeight(34);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);
        if (m_hover) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(52, 56, 61));
            painter.drawRoundedRect(QRectF(0, 1, width(), height() - 2), 8, 8);
        }
        painter.setPen(QPen(theme::text()));
        painter.setFont(theme::arabicFont(13));
        painter.drawText(QRectF(6, 0, width() - 40, height()), Qt::AlignRight | Qt::AlignVCenter, m_label);
        paintGlyph(painter, m_glyph, QRectF(width() - 30, height() / 2.0 - 9, 18, 18), theme::textMuted());
    }

    void enterEvent(QEnterEvent *) override
    {
        m_hover = true;
        update();
    }

    void leaveEvent(QEvent *) override
    {
        m_hover = false;
        update();
    }

    void mouseReleaseEvent(QMouseEvent *event) override
    {
        if (m_onClick && rect().contains(event->pos()))
            m_onClick();
    }

private:
    QString m_label;
    Glyph m_glyph;
    std::function<void()> m_onClick;
    bool m_hover = false;
};

} // namespace

StartMenu::StartMenu(SettingsStore *settings, QWidget *parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint)
    , m_settings(settings)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setLayoutDirection(Qt::RightToLeft);
    setFixedSize(kMenuWidth, kMenuHeight);
    m_apps = AppCatalog::load();
    if (m_apps.isEmpty())
        m_apps = AppCatalog::fallback();
    buildUi();
    refreshStyle();
}

void StartMenu::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    m_body = new QWidget(this);
    m_body->setObjectName(QStringLiteral("body"));
    outer->addWidget(m_body);

    auto *column = new QVBoxLayout(m_body);
    column->setContentsMargins(14, 12, 14, 12);
    column->setSpacing(8);

    auto *header = new QHBoxLayout();
    header->setSpacing(8);
    auto *logo = new QLabel(m_body);
    logo->setPixmap(makeGlyphIcon(Glyph::Palm, 28, QColor(214, 217, 220)).pixmap(28, 28));
    auto *title = new QLabel(QStringLiteral("صخر"), m_body);
    title->setFont(theme::arabicFont(20, QFont::DemiBold));
    auto *version = new QLabel(QCoreApplication::applicationVersion(), m_body);
    version->setFont(theme::arabicFont(11));
    version->setStyleSheet(QStringLiteral("color:#8d949b;"));
    header->addWidget(logo);
    header->addWidget(title);
    header->addStretch(1);
    header->addWidget(version);
    column->addLayout(header);

    m_search = new QLineEdit(m_body);
    m_search->setPlaceholderText(QStringLiteral("ابحث عن تطبيق"));
    m_search->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    m_search->setLayoutDirection(Qt::RightToLeft);
    connect(m_search, &QLineEdit::textChanged, this, &StartMenu::applyFilter);
    column->addWidget(m_search);

    m_results = new QListWidget(m_body);
    m_results->setFixedHeight(152);
    m_results->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_results->hide();
    connect(m_results, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        emit appActivated(item->data(Qt::UserRole).toString());
    });
    column->addWidget(m_results);

    m_rowsLayout = new QVBoxLayout();
    m_rowsLayout->setSpacing(2);
    m_rowsLayout->addWidget(new ClickableRow(QStringLiteral("كل التطبيقات"), Glyph::Grid,
                                             [this]() { showAllApps(); }, m_body));
    m_rowsLayout->addWidget(new ClickableRow(QStringLiteral("الملفات الحديثة"), Glyph::Clock,
                                             []() {}, m_body));
    m_rowsLayout->addWidget(new ClickableRow(QStringLiteral("الأدوات"), Glyph::Hash,
                                             []() {}, m_body));
    column->addLayout(m_rowsLayout);

    auto *separator = new QFrame(m_body);
    separator->setFrameShape(QFrame::HLine);
    separator->setStyleSheet(QStringLiteral("color:#33373c;"));
    column->addWidget(separator);

    auto *buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    const QVector<QPair<QString, PowerAction>> sessionButtons = {
        {QStringLiteral("إغلاق النظام"), PowerAction::Shutdown},
        {QStringLiteral("إعادة التشغيل"), PowerAction::Reboot},
        {QStringLiteral("قفل"), PowerAction::Lock},
    };
    for (const auto &entry : sessionButtons) {
        auto *button = new QPushButton(entry.first, m_body);
        button->setCursor(Qt::PointingHandCursor);
        button->setFont(theme::arabicFont(11));
        const PowerAction action = entry.second;
        connect(button, &QPushButton::clicked, this, [this, action]() {
            // Nothing here powers the machine down yet: that is milestone 2's
            // job, and it has to go through logind, never a raw exec.
            emit powerActionRequested(action);
        });
        buttons->addWidget(button);
    }
    column->addLayout(buttons);
}

void StartMenu::refreshStyle()
{
    const int alpha = theme::menuSurface(m_settings->transparencyPercent()).alpha();
    m_body->setStyleSheet(QStringLiteral(
        "#body { background: rgba(30,31,33,%1); border: 1px solid #34383d; border-radius: 14px; }"
        "QLabel { color: #e6e6e6; }"
        "QLineEdit { background: #2b2e33; border: none; border-radius: 10px;"
        "            padding: 8px 12px; color: #e6e6e6; selection-background-color: #3d444b; }"
        "QListWidget { background: transparent; border: none; color: #e6e6e6; }"
        "QListWidget::item { padding: 4px 6px; border-radius: 8px; }"
        "QListWidget::item:selected { background: #34383d; }"
        "QPushButton { background: #2b2e33; border: none; border-radius: 10px;"
        "              color: #e6e6e6; padding: 9px 6px; }"
        "QPushButton:hover { background: #34383d; }"
        "QPushButton:pressed { background: #3d444b; }")
                              .arg(alpha));
}

void StartMenu::popUp(const QRect &panelGeometry, int rightEdge, bool animated)
{
    refreshStyle();
    m_search->clear();
    setRowsVisible(true);
    m_results->hide();

    const int x = rightEdge - width();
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
    focusSearch();
}

void StartMenu::setCaptureMode(bool on)
{
    if (on)
        setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
}

void StartMenu::focusSearch()
{
    m_search->setFocus(Qt::PopupFocusReason);
}

void StartMenu::setRowsVisible(bool visible)
{
    for (int i = 0; i < m_rowsLayout->count(); ++i) {
        if (QWidget *row = m_rowsLayout->itemAt(i)->widget())
            row->setVisible(visible);
    }
}

void StartMenu::showAllApps()
{
    setRowsVisible(false);
    m_results->clear();
    m_results->show();
    for (const AppEntry &app : m_apps) {
        auto *item = new QListWidgetItem(app.name, m_results);
        item->setData(Qt::UserRole, app.id);
        item->setFont(theme::arabicFont(13));
    }
}

void StartMenu::applyFilter(const QString &text)
{
    const QString query = text.trimmed();
    if (query.isEmpty()) {
        m_results->hide();
        setRowsVisible(true);
        return;
    }

    setRowsVisible(false);
    m_results->clear();
    m_results->show();
    for (const AppEntry &app : m_apps) {
        if (!app.name.contains(query, Qt::CaseInsensitive))
            continue;
        auto *item = new QListWidgetItem(app.name, m_results);
        item->setData(Qt::UserRole, app.id);
        item->setFont(theme::arabicFont(13));
    }
}

} // namespace sakhr
