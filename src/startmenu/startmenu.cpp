#include "startmenu/startmenu.h"

#include <QDateTime>
#include <QKeyEvent>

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

#include "core/assets.h"
#include "core/glyphs.h"
#include "core/settingsstore.h"
#include "core/theme.h"

namespace sakhr {
namespace {

// Tokens: menu-width 392, menu-padding 14 14 10, menu radius 8 8 0 0,
// search-height 34, row-height 40, power-btn height 46.
constexpr int kMenuWidth = 392;
constexpr int kMenuPaddingX = 14;
constexpr int kMenuPaddingTop = 14;
constexpr int kMenuPaddingBottom = 10;
constexpr int kSearchHeight = 34;
constexpr int kRowHeight = 40;
// How many program rows the list shows before it scrolls. Six keeps the whole
// menu above the panel on a 800 px screen with room for the footer.
constexpr int kResultRows = 6;
constexpr int kPowerHeight = 46;
constexpr int kEffectsDurationMs = 160;

// Arabic is written with letters people type differently: an alef with or
// without a hamza, a taa marbuta or a haa, a yaa or an alef maqsura, and
// diacritics that most keyboards do not produce at all. Searching a distro's
// application names means folding those together, or half the searches miss.
QString normalise(const QString &text)
{
    QString out;
    out.reserve(text.size());
    for (QChar character : text) {
        const ushort code = character.unicode();
        if (code >= 0x064B && code <= 0x0652)
            continue; // the diacritics
        if (code == 0x0640)
            continue; // the tatweel
        switch (code) {
        case 0x0623: // alef with hamza above
        case 0x0625: // alef with hamza below
        case 0x0622: // alef with madda
        case 0x0671: // alef wasla
            out.append(QChar(0x0627));
            break;
        case 0x0629: // taa marbuta
            out.append(QChar(0x0647));
            break;
        case 0x0649: // alef maqsura
            out.append(QChar(0x064A));
            break;
        case 0x0624: // waw with hamza
            out.append(QChar(0x0648));
            break;
        case 0x0626: // yaa with hamza
            out.append(QChar(0x064A));
            break;
        default:
            out.append(character.toLower());
        }
    }
    return out;
}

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
        setFixedHeight(kRowHeight);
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
            painter.setBrush(theme::rowSelected());
            painter.drawRoundedRect(QRectF(0, 0, width(), height()), 6, 6);
        }
        painter.setPen(QPen(theme::rowLabel()));
        painter.setFont(theme::arabicFont(12));
        painter.drawText(QRectF(10, 0, width() - 10 - 10 - 17 - 11 - 13, height()),
                         Qt::AlignRight | Qt::AlignVCenter, m_label);
        paintGlyph(painter, m_glyph, QRectF(width() - 10 - 17, height() / 2.0 - 8.5, 17, 17), theme::rowIcon());
        painter.setPen(QPen(theme::rowChevron()));
        painter.setFont(theme::arabicFont(13));
        painter.drawText(QRectF(width() - 10 - 13, 0, 13, height()), Qt::AlignCenter, QStringLiteral("‹"));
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
    setFixedWidth(kMenuWidth);
    m_apps = AppCatalog::load();
    if (m_apps.isEmpty())
        m_apps = AppCatalog::fallback();
    buildUi();
    refreshStyle();
    adjustSize();
}

void StartMenu::buildUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    m_body = new QWidget(this);
    m_body->setObjectName(QStringLiteral("body"));
    outer->addWidget(m_body);

    auto *column = new QVBoxLayout(m_body);
    column->setContentsMargins(kMenuPaddingX, kMenuPaddingTop, kMenuPaddingX, kMenuPaddingBottom);
    column->setSpacing(8);

    auto *header = new QHBoxLayout();
    header->setSpacing(8);
    auto *logo = new QLabel(m_body);
    const QPixmap mark = assets::logo(26, theme::rowIcon());
    logo->setPixmap(mark.isNull() ? makeGlyphIcon(Glyph::Palm, 26, theme::rowIcon()).pixmap(26, 26)
                                  : mark);
    auto *title = new QLabel(QStringLiteral("صخر"), m_body);
    title->setFont(theme::arabicFont(14.5, QFont::DemiBold));
    auto *version = new QLabel(QCoreApplication::applicationVersion(), m_body);
    version->setFont(theme::arabicFont(9.5));
    // The version is how we know what he was running when he reports something, so
    // it is ink like any other: #9aa0a6 on the menu surface is 4.90:1, where #7f858b
    // was 2.73:1 and read as a smudge.
    version->setStyleSheet(QStringLiteral("color:#9aa0a6;"));
    header->addWidget(logo);
    header->addWidget(title);
    header->addStretch(1);
    header->addWidget(version);
    column->addLayout(header);

    m_search = new QLineEdit(m_body);
    m_search->setPlaceholderText(QStringLiteral("ابحث عن تطبيق"));
    m_search->setFixedHeight(kSearchHeight);
    // Right to left, so the box reads the way the menu does. The alignment is
    // asked for on the left because Qt flips left and right for a right-to-left
    // widget: asking for the right put the placeholder at the far left while the
    // caret sat at the right, and one of them had to move.
    m_search->setLayoutDirection(Qt::RightToLeft);
    m_search->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    connect(m_search, &QLineEdit::textChanged, this, &StartMenu::applyFilter);
    // Enter starts what the search found first, the way Windows does: the list
    // is already ordered the way it is shown, so the first row is the answer.
    connect(m_search, &QLineEdit::returnPressed, this, [this]() {
        const int row = m_results->currentRow();
        activateRow(row >= 0 ? row : 0);
    });
    column->addWidget(m_search);

    m_results = new QListWidget(m_body);
    m_results->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    m_results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_results->setUniformItemSizes(true);
    m_results->hide();
    // A single click opens what the row names. itemActivated alone is Enter or a
    // double click, and a row that needs a second click to do anything is a row
    // that does nothing.
    const auto activate = [this](QListWidgetItem *item) {
        if (!item)
            return;
        if (m_resultsAreFiles) {
            hide();
            emit fileRequested(item->data(Qt::UserRole).toString());
            return;
        }
        emit appActivated(item->data(Qt::UserRole).toString());
    };
    connect(m_results, &QListWidget::itemActivated, this, activate);
    connect(m_results, &QListWidget::itemClicked, this, activate);
    column->addWidget(m_results);

    m_empty = new QLabel(QStringLiteral("لا توجد نتائج"), m_body);
    m_empty->setFont(theme::arabicFont(12));
    m_empty->setAlignment(Qt::AlignCenter);
    m_empty->setFixedHeight(kRowHeight);
    m_empty->hide();
    column->addWidget(m_empty);

    m_rowsLayout = new QVBoxLayout();
    m_rowsLayout->setSpacing(2);
    m_allAppsRow = new ClickableRow(QStringLiteral("كل التطبيقات"), Glyph::Grid,
                                   [this]() { showAllApps(); }, m_body);
    m_rowsLayout->addWidget(m_allAppsRow);
    // The recent files row reads the machine's own recently-used list. When that
    // list is empty or absent the row is not there at all: an empty box promises
    // content it does not have.
    m_recentRow = new ClickableRow(QStringLiteral("الملفات الحديثة"), Glyph::Clock,
                                   [this]() { showRecentFiles(); }, m_body);
    m_rowsLayout->addWidget(m_recentRow);
    m_rowsLayout->addWidget(new ClickableRow(QStringLiteral("الأدوات"), Glyph::Hash,
                                             [this]() {
        emit noticeRequested(QStringLiteral("الأدوات"),
                             QStringLiteral("قائمة الأدوات لم تُنجز بعد."));
    }, m_body));
    column->addLayout(m_rowsLayout);

    auto *separator = new QFrame(m_body);
    separator->setFrameShape(QFrame::HLine);
    separator->setStyleSheet(QStringLiteral("color:#33373c;"));
    column->addWidget(separator);

    auto *buttons = new QHBoxLayout();
    buttons->setSpacing(8);
    const QVector<QPair<QString, PowerAction>> sessionButtons = {
        {QStringLiteral("إيقاف التشغيل"), PowerAction::Shutdown},
        {QStringLiteral("إعادة التشغيل"), PowerAction::Reboot},
        {QStringLiteral("قفل"), PowerAction::Lock},
    };
    for (const auto &entry : sessionButtons) {
        auto *button = new QPushButton(entry.first, m_body);
        if (entry.second == PowerAction::Lock)
            m_lockButton = button;
        button->setCursor(Qt::PointingHandCursor);
        button->setFixedHeight(kPowerHeight);
        button->setFont(theme::arabicFont(9.5));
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

void StartMenu::setLockAvailable(bool available, const QString &reason)
{
    if (!m_lockButton)
        return;
    m_lockButton->setEnabled(available);
    m_lockButton->setToolTip(available ? QString() : reason);
    if (!available)
        m_lockButton->setText(QStringLiteral("قفل"));
}

void StartMenu::activateRow(int row)
{
    if (row < 0 || row >= m_results->count())
        return;
    const QString id = m_results->item(row)->data(Qt::UserRole).toString();
    hide();
    emit appActivated(id);
}

void StartMenu::keyPressEvent(QKeyEvent *event)
{
    const bool superKey = event->key() == Qt::Key_Super_L || event->key() == Qt::Key_Super_R
        || event->key() == Qt::Key_Meta;
    if (superKey || event->key() == Qt::Key_Escape) {
        hide();
        event->accept();
        return;
    }
    // The arrows walk the results and Enter takes the one that is lit, which is
    // what every search box on this platform does.
    if (m_results->isVisible() && m_results->count() > 0) {
        if (event->key() == Qt::Key_Down || event->key() == Qt::Key_Up) {
            const int count = int(m_results->count());
            int row = m_results->currentRow();
            row = event->key() == Qt::Key_Down ? row + 1 : row - 1;
            if (row < 0)
                row = count - 1;
            if (row >= count)
                row = 0;
            m_results->setCurrentRow(row);
            event->accept();
            return;
        }
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            const int row = m_results->currentRow();
            activateRow(row >= 0 ? row : 0);
            event->accept();
            return;
        }
    }
    QWidget::keyPressEvent(event);
}

void StartMenu::refreshStyle()
{
    m_body->setStyleSheet(QStringLiteral(
        "#body { background: #232528; border: 1px solid #373a3f;"
        "        border-radius: 8px 8px 0 0; }"
        "QLabel { color: #d3d7db; }"
        "QLineEdit { background: #2a2d31; border: 1px solid #3b3f44; border-radius: 6px;"
        "            padding: 0 10px; color: #d3d7db; selection-background-color: #3b3f44; }"
        "QListWidget { background: transparent; border: none; color: #d3d7db; }"
        "QListWidget::item { padding: 4px 6px; border-radius: 6px; }"
        "QListWidget::item:selected { background: #2a2d31; }"
        "QPushButton { background: #2a2d31; border: 1px solid #363940; border-radius: 6px;"
        "              color: #a9aeb4; padding: 0 6px; }")
        );
}

void StartMenu::popUp(const QRect &panelGeometry, int rightEdge, bool animated)
{
    refreshStyle();
    m_search->clear();
    setRowsVisible(true);
    refreshRecentRow();
    m_resultsAreFiles = false;
    m_results->hide();
    if (m_empty)
        m_empty->hide();

    // Tokens: menu-right 12, menu-bottom 46 (the menu sits on the panel).
    m_panelTop = panelGeometry.top();
    m_rightEdge = rightEdge;
    const int x = rightEdge - width();
    const int y = panelGeometry.top() - height();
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

bool StartMenu::event(QEvent *event)
{
    switch (event->type()) {
    case QEvent::Show:
        qInfo("sakhr-shell: menu shown at %lld", QDateTime::currentMSecsSinceEpoch());
        break;
    case QEvent::Hide:
        qInfo("sakhr-shell: menu hidden at %lld", QDateTime::currentMSecsSinceEpoch());
        break;
    case QEvent::Close:
        qInfo("sakhr-shell: menu closed at %lld", QDateTime::currentMSecsSinceEpoch());
        break;
    case QEvent::WindowDeactivate:
        qInfo("sakhr-shell: menu deactivated at %lld", QDateTime::currentMSecsSinceEpoch());
        break;
    default:
        break;
    }
    return QWidget::event(event);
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

QString StartMenu::allAppsGeometry() const
{
    if (!isVisible() || !m_allAppsRow || !m_allAppsRow->isVisible())
        return QString();
    const QRect row(m_allAppsRow->mapToGlobal(QPoint(0, 0)), m_allAppsRow->size());
    return QStringLiteral("all-apps=%1,%2,%3,%4")
        .arg(row.left())
        .arg(row.top())
        .arg(row.width())
        .arg(row.height());
}

QString StartMenu::recentGeometry() const
{
    if (!isVisible() || !m_recentRow)
        return QString();
    // The row reports its place while it is on screen; once it has been clicked
    // the rows give way to the file list, so the row's own visibility cannot be
    // a condition for reporting where the files went.
    QString geometry;
    if (m_recentRow->isVisible()) {
        const QRect row(m_recentRow->mapToGlobal(QPoint(0, 0)), m_recentRow->size());
        geometry = QStringLiteral("recent-row=%1,%2,%3,%4")
                       .arg(row.left())
                       .arg(row.top())
                       .arg(row.width())
                       .arg(row.height());
    }
    // The first file is only there once the row has been clicked: the menu says
    // where it put it, so the probe clicks the drawn row and not a guess.
    if (m_resultsAreFiles && m_results->isVisible() && m_results->count() > 0) {
        const QRect first = m_results->visualItemRect(m_results->item(0));
        const QPoint point =
            m_results->viewport()->mapToGlobal(QPoint(first.center().x(), first.center().y()));
        if (!geometry.isEmpty())
            geometry += QLatin1Char(' ');
        geometry += QStringLiteral("recent-first=%1,%2").arg(point.x()).arg(point.y());
    }
    return geometry;
}

int StartMenu::recentCount() const
{
    return int(recentFiles().size());
}

int StartMenu::resultCount() const
{
    return m_results->isVisible() ? int(m_results->count()) : 0;
}

void StartMenu::setRowsVisible(bool visible)
{
    for (int i = 0; i < m_rowsLayout->count(); ++i) {
        if (QWidget *row = m_rowsLayout->itemAt(i)->widget())
            row->setVisible(visible);
    }
}

void StartMenu::refreshRecentRow()
{
    m_recent = recentFiles();
    if (m_recentRow)
        m_recentRow->setVisible(!m_recent.isEmpty());
}

void StartMenu::showRecentFiles()
{
    refreshRecentRow();
    if (m_recent.isEmpty()) {
        // The list emptied since the menu was drawn: say so, do not draw a box
        // with nothing in it.
        emit noticeRequested(QStringLiteral("الملفات الحديثة"),
                             QStringLiteral("لا توجد ملفات حديثة على الجهاز."));
        return;
    }
    setRowsVisible(false);
    m_resultsAreFiles = true;
    m_results->clear();
    m_results->show();
    if (m_empty)
        m_empty->hide();
    for (const RecentFile &file : m_recent) {
        auto *item = new QListWidgetItem(file.name, m_results);
        item->setData(Qt::UserRole, file.path);
        item->setToolTip(file.path);
        item->setFont(theme::arabicFont(13));
    }
}

void StartMenu::showAllApps()
{
    setRowsVisible(false);
    m_resultsAreFiles = false;
    m_results->clear();
    m_results->show();
    if (m_empty)
        m_empty->hide();
    for (const AppEntry &app : m_apps) {
        auto *item = new QListWidgetItem(app.name, m_results);
        item->setData(Qt::UserRole, app.id);
        item->setFont(theme::arabicFont(13));
    }
    fitResults();
}

void StartMenu::fitResults()
{
    const int rows = m_results->count();
    if (rows <= 0) {
        m_results->setFixedHeight(0);
        return;
    }
    const int rowHeight = qMax(1, m_results->sizeHintForRow(0));
    const int shown = qMin(rows, kResultRows);
    m_results->setFixedHeight(shown * rowHeight + 2 * m_results->frameWidth());
    m_results->setVerticalScrollBarPolicy(rows > shown ? Qt::ScrollBarAlwaysOn
                                                       : Qt::ScrollBarAlwaysOff);
    reanchor();
}

void StartMenu::reanchor()
{
    if (!isVisible() || m_panelTop <= 0)
        return;
    adjustSize();
    move(m_rightEdge - width(), m_panelTop - height());
}

void StartMenu::applyFilter(const QString &text)
{
    const QString query = text.trimmed();
    if (query.isEmpty()) {
        m_results->clear();
        m_results->hide();
        if (m_empty)
            m_empty->hide();
        setRowsVisible(true);
        reanchor();
        return;
    }

    setRowsVisible(false);
    m_results->clear();
    const QString folded = normalise(query);
    for (const AppEntry &app : m_apps) {
        // Name first, then the command it runs: someone who knows the program
        // by its executable name finds it too.
        if (!normalise(app.name).contains(folded)
            && !app.exec.contains(query, Qt::CaseInsensitive))
            continue;
        auto *item = new QListWidgetItem(app.name, m_results);
        item->setData(Qt::UserRole, app.id);
        item->setFont(theme::arabicFont(13));
    }
    const bool any = m_results->count() > 0;
    fitResults();
    m_results->setVisible(any);
    m_empty->setVisible(!any);
    if (any)
        m_results->setCurrentRow(0);
}

} // namespace sakhr
