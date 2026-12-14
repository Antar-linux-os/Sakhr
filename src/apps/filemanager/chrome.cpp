#include "chrome.h"

#include "ui/alignment.h"

#include <QAction>
#include <QApplication>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStandardPaths>
#include <QWheelEvent>
#include <QToolButton>
#include <QUrl>

#include "core/theme.h"
#include "core/fieldchrome.h"

#include "tokens.h"

namespace sakhr::fm {

QPalette lightPalette()
{
    QPalette palette;
    palette.setColor(QPalette::Window, tokens::winBg);
    palette.setColor(QPalette::WindowText, tokens::winText);
    palette.setColor(QPalette::Base, tokens::fieldBg);
    palette.setColor(QPalette::AlternateBase, tokens::gridBg);
    palette.setColor(QPalette::Text, tokens::fieldText);
    palette.setColor(QPalette::PlaceholderText, tokens::fieldPlaceholder);
    palette.setColor(QPalette::Button, tokens::toolbarBg);
    palette.setColor(QPalette::ButtonText, tokens::fieldText);
    palette.setColor(QPalette::Highlight, tokens::cellSelected);
    palette.setColor(QPalette::HighlightedText, tokens::cellSelectedText);
    palette.setColor(QPalette::ToolTipBase, tokens::fieldBg);
    palette.setColor(QPalette::ToolTipText, tokens::fieldText);
    return palette;
}

void applyLightDefaults(QApplication &app)
{
    app.setLayoutDirection(Qt::RightToLeft);
    app.setFont(theme::arabicFont(tokens::fontPathField));
    app.setPalette(lightPalette());
}

namespace {

QPixmap glyphPixmap(Glyph glyph, int size, const QColor &color)
{
    return makeGlyphIcon(glyph, size, color).pixmap(size, size);
}

QIcon toolbarIcon(Glyph glyph)
{
    QIcon icon;
    icon.addPixmap(glyphPixmap(glyph, tokens::toolbarIconSize, tokens::toolbarIcon), QIcon::Normal);
    icon.addPixmap(glyphPixmap(glyph, tokens::toolbarIconSize, tokens::disabledIcon), QIcon::Disabled);
    return icon;
}

QString placePath(QStandardPaths::StandardLocation location)
{
    return QStandardPaths::writableLocation(location);
}

// The window's own corners. The title bar rounds the top pair and the sidebar
// rounds the bottom pair; the grid rounds the other bottom corner.
QPainterPath topRoundedRect(const QRectF &rect, qreal radius)
{
    QPainterPath path;
    path.moveTo(rect.left(), rect.bottom());
    path.lineTo(rect.left(), rect.top() + radius);
    path.quadTo(rect.topLeft(), QPointF(rect.left() + radius, rect.top()));
    path.lineTo(rect.right() - radius, rect.top());
    path.quadTo(rect.topRight(), QPointF(rect.right(), rect.top() + radius));
    path.lineTo(rect.right(), rect.bottom());
    path.closeSubpath();
    return path;
}

} // namespace

// ---- TitleBar ---------------------------------------------------------------

TitleBar::TitleBar(const QString &title, QWidget *parent)
    : QWidget(parent)
    , title_(title)
{
    setFixedHeight(tokens::titlebarHeight);
    setCursor(Qt::ArrowCursor);
}

void TitleBar::setTitle(const QString &title)
{
    title_ = title;
    update();
}

QRect TitleBar::dotRect(int index) const
{
    const int x = tokens::titlebarPadding + index * (tokens::titlebarDotSize + tokens::titlebarDotGap);
    const int y = (height() - tokens::titlebarDotSize) / 2;
    return QRect(x, y, tokens::titlebarDotSize, tokens::titlebarDotSize);
}

int TitleBar::dotAt(const QPoint &pos) const
{
    for (int i = 0; i < 3; ++i) {
        if (dotRect(i).adjusted(-3, -4, 3, 4).contains(pos))
            return i;
    }
    return -1;
}

void TitleBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF box(0, 0, width(), height());
    QPainterPath frame = topRoundedRect(box, tokens::radiusWindow);
    painter.setClipPath(frame);
    painter.fillPath(frame, tokens::titlebarBg);

    painter.setPen(QPen(tokens::titlebarBorderBottom, 1));
    painter.drawLine(QPointF(0, height() - 0.5), QPointF(width(), height() - 0.5));

    // The three dots, left to right: minimise, maximise, close.
    painter.setPen(Qt::NoPen);
    painter.setBrush(tokens::titlebarDot);
    for (int i = 0; i < 3; ++i) {
        const QRect dot = dotRect(i);
        painter.drawRoundedRect(QRectF(dot), tokens::radiusTitlebarDot, tokens::radiusTitlebarDot);
    }

    painter.setFont(theme::arabicFont(tokens::fontWindowTitle));
    painter.setPen(tokens::titlebarTitle);
    const QRect textRect(tokens::titlebarPadding, 0, width() - 2 * tokens::titlebarPadding,
                         height());
    painter.setLayoutDirection(Qt::LeftToRight);
    painter.drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, title_);
}

void TitleBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const int dot = dotAt(event->pos());
    if (dot == 0) {
        Q_EMIT minimizeClicked();
        return;
    }
    if (dot == 1) {
        Q_EMIT maximizeClicked();
        return;
    }
    if (dot == 2) {
        Q_EMIT closeClicked();
        return;
    }
    dragging_ = true;
    dragOffset_ = event->globalPosition().toPoint() - window()->frameGeometry().topLeft();
    event->accept();
}

void TitleBar::mouseMoveEvent(QMouseEvent *event)
{
    if (dragging_ && (event->buttons() & Qt::LeftButton)) {
        window()->move(event->globalPosition().toPoint() - dragOffset_);
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void TitleBar::mouseReleaseEvent(QMouseEvent *event)
{
    dragging_ = false;
    QWidget::mouseReleaseEvent(event);
}

void TitleBar::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && dotAt(event->pos()) < 0) {
        Q_EMIT maximizeClicked();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}

// ---- NavigationBar ----------------------------------------------------------

NavigationBar::NavigationBar(QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(tokens::toolbarHeight);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(tokens::toolbarPadding, 7, tokens::toolbarPadding, 7);
    layout->setSpacing(tokens::toolbarGap);

    auto makeButton = [this](Glyph glyph, const QString &tip) {
        auto *button = new QToolButton(this);
        button->setIcon(toolbarIcon(glyph));
        button->setIconSize(QSize(tokens::toolbarIconSize, tokens::toolbarIconSize));
        button->setFixedSize(22, tokens::pathFieldHeight);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tip);
        button->setAutoRaise(true);
        button->setFocusPolicy(Qt::NoFocus);
        return button;
    };

    // In RTL the leading edge is the right one, so back is added first and the
    // menu button last: back, forward, path, search, menu, right to left.
    back_ = makeButton(Glyph::ChevronRight, QStringLiteral("رجوع"));
    forward_ = makeButton(Glyph::ChevronLeft, QStringLiteral("تقدم"));
    menu_ = makeButton(Glyph::Menu, QStringLiteral("القائمة"));

    path_ = new QLineEdit(this);
    path_->setFixedHeight(tokens::pathFieldHeight);
    path_->setObjectName(QStringLiteral("pathField"));
    path_->setAlignment(sakhr::ui::rightMiddle());

    search_ = new QLineEdit(this);
    search_->setFixedSize(tokens::searchFieldWidth, tokens::pathFieldHeight);
    search_->setObjectName(QStringLiteral("searchField"));
    search_->setAlignment(sakhr::ui::rightMiddle());
    search_->setPlaceholderText(QStringLiteral("بحث"));
    QPalette searchPalette = search_->palette();
    searchPalette.setColor(QPalette::PlaceholderText, tokens::fieldPlaceholder);
    search_->setPalette(searchPalette);
    search_->addAction(makeGlyphIcon(Glyph::Search, tokens::searchFieldIcon, tokens::fieldIcon),
                       QLineEdit::LeadingPosition);

    layout->addWidget(back_);
    layout->addWidget(forward_);
    layout->addWidget(path_, 1);
    layout->addWidget(search_);
    layout->addWidget(menu_);

    // The input chrome comes from core, so the store's button and this field are
    // the same fill, the same border and the same radius.
    setStyleSheet(sakhr::pane::inputChrome() + QStringLiteral(
        "QLineEdit {"
        "  selection-background-color: #cfd3d8;"
        "  selection-color: #23262a;"
        "}"
        "QLineEdit:focus { border: 1px solid #9ea3a9; }"
        "#pathField { padding: 0 10px; }"
        "#searchField { padding: 0 8px; }"
        "QToolButton { border: none; background: transparent; }"
        "QToolButton:hover { background: #d9dbde; border-radius: 5px; }"
        "QToolButton:pressed { background: #cfd3d8; border-radius: 5px; }"));

    const QFont fieldFont = theme::arabicFont(tokens::fontPathField);
    path_->setFont(fieldFont);
    search_->setFont(theme::arabicFont(tokens::fontSearchText));

    connect(back_, &QToolButton::clicked, this, &NavigationBar::backClicked);
    connect(forward_, &QToolButton::clicked, this, &NavigationBar::forwardClicked);
    connect(menu_, &QToolButton::clicked, this, &NavigationBar::menuClicked);
    connect(path_, &QLineEdit::returnPressed, this,
            [this]() { Q_EMIT pathEntered(path_->text()); });
    connect(search_, &QLineEdit::textChanged, this, &NavigationBar::searchChanged);

    setHistoryEnabled(false, false);
}

void NavigationBar::setPathText(const QString &text)
{
    if (path_->text() != text)
        path_->setText(text);
}

void NavigationBar::setHistoryEnabled(bool back, bool forward)
{
    back_->setEnabled(back);
    forward_->setEnabled(forward);
}

void NavigationBar::setSearchText(const QString &text)
{
    if (search_->text() != text)
        search_->setText(text);
}

QString NavigationBar::searchText() const
{
    return search_->text();
}

void NavigationBar::focusSearch()
{
    search_->setFocus(Qt::ShortcutFocusReason);
    search_->selectAll();
}

void NavigationBar::focusPath()
{
    path_->setFocus(Qt::ShortcutFocusReason);
    path_->selectAll();
}

void NavigationBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), tokens::toolbarBg);
    painter.setPen(QPen(tokens::toolbarBorderBottom, 1));
    painter.drawLine(QPointF(0, height() - 0.5), QPointF(width(), height() - 0.5));
}

// ---- TabBar -----------------------------------------------------------------

TabBar::TabBar(QWidget *parent)
    : QTabBar(parent)
{
    setMouseTracking(true);
    setDrawBase(false);
    setExpanding(false);
    setMovable(true);
    setUsesScrollButtons(true);
    setElideMode(Qt::ElideRight);
    setFocusPolicy(Qt::NoFocus);
    setLayoutDirection(Qt::RightToLeft);
    setFixedHeight(30);
    setStyleSheet(QStringLiteral(
        "QTabBar { background: #d9dbde; }"
        "QTabBar::tab { background: #d9dbde; color: #3a3d41; border: none;"
        "  padding: 5px 10px; margin: 4px 2px 0 2px;"
        "  border-top-left-radius: 5px; border-top-right-radius: 5px; }"
        "QTabBar::tab:selected { background: #eceef0; color: #2b2d30; }"
        "QTabBar::tab:hover:!selected { background: #cfd3d8; }"));
}

void TabBar::syncButtons()
{
    while (buttons_.size() > count()) {
        QToolButton *button = buttons_.takeLast();
        button->deleteLater();
    }
    while (buttons_.size() < count()) {
        const int index = buttons_.size();
        auto *button = new QToolButton(this);
        button->setIcon(makeGlyphIcon(Glyph::Close, 10, tokens::titlebarDot));
        button->setIconSize(QSize(10, 10));
        button->setFixedSize(16, 16);
        button->setAutoRaise(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setFocusPolicy(Qt::NoFocus);
        button->setToolTip(QStringLiteral("إغلاق التبويب"));
        button->setStyleSheet(QStringLiteral(
            "QToolButton { border: none; background: transparent; border-radius: 3px; }"
            "QToolButton:hover { background: #cfd3d8; }"));
        connect(button, &QToolButton::clicked, this, [this, index]() {
            Q_EMIT tabCloseRequested(index);
        });
        setTabButton(index, QTabBar::LeftSide, button);
        buttons_.append(button);
    }
    updateVisibility();
}

void TabBar::setCurrentTab(int index)
{
    current_ = index;
    syncButtons();
}

void TabBar::updateVisibility()
{
    for (int i = 0; i < buttons_.size(); ++i) {
        const bool shown = (i == current_ || i == hovered_) && count() > 1;
        buttons_.at(i)->setVisible(shown);
    }
}

void TabBar::mouseMoveEvent(QMouseEvent *event)
{
    const int index = tabAt(event->pos());
    if (index != hovered_) {
        hovered_ = index;
        updateVisibility();
    }
    QTabBar::mouseMoveEvent(event);
}

void TabBar::leaveEvent(QEvent *event)
{
    if (hovered_ != -1) {
        hovered_ = -1;
        updateVisibility();
    }
    QTabBar::leaveEvent(event);
}

// ---- GridArea ---------------------------------------------------------------

GridArea::GridArea(QWidget *parent)
    : QWidget(parent)
{
}

void GridArea::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QRectF box(rect());
    QPainterPath path;
    path.moveTo(box.topLeft());
    path.lineTo(box.right(), box.top());
    path.lineTo(box.right(), box.bottom());
    path.lineTo(box.left() + tokens::radiusWindow, box.bottom());
    path.quadTo(box.bottomLeft(), QPointF(box.left(), box.bottom() - tokens::radiusWindow));
    path.closeSubpath();
    painter.setClipPath(path);
    painter.fillPath(path, tokens::gridBg);
}

// ---- Sidebar ----------------------------------------------------------------

Sidebar::Sidebar(QWidget *parent)
    : QWidget(parent)
{
    setFixedWidth(tokens::sidebarWidth);
    setMouseTracking(true);

    places_ = {
        {QStringLiteral("الرئيسية"), Glyph::Home, placePath(QStandardPaths::HomeLocation)},
        {QStringLiteral("سطح المكتب"), Glyph::Desktop, placePath(QStandardPaths::DesktopLocation)},
        {QStringLiteral("التنزيلات"), Glyph::Download, placePath(QStandardPaths::DownloadLocation)},
        {QStringLiteral("المستندات"), Glyph::Documents, placePath(QStandardPaths::DocumentsLocation)},
        {QStringLiteral("الصور"), Glyph::Image, placePath(QStandardPaths::PicturesLocation)},
        {QStringLiteral("الموسيقى"), Glyph::Music, placePath(QStandardPaths::MusicLocation)},
        {QStringLiteral("الفيديو"), Glyph::Video, placePath(QStandardPaths::MoviesLocation)},
        // Not a folder: the trash has no useful view of its own (the files in
        // ~/.local/share/Trash/files have lost their names' meaning without the
        // .trashinfo beside them), so this row opens the window that owns it.
        // The path is the marker the window reads.
        {QStringLiteral("سلة المحذوفات"), Glyph::Trash, QStringLiteral("trash:")},
    };
    devices_.append({QStringLiteral("القرص المحلي"), QStringLiteral("/")});
    layoutRows();
}

void Sidebar::setDevices(const QVector<DeviceEntry> &devices)
{
    if (devices.isEmpty())
        return;
    devices_ = devices;
    layoutRows();
    update();
}

void Sidebar::layoutRows()
{
    const QFont headingFont = theme::arabicFont(tokens::fontSidebarHeading);
    const int headingHeight = tokens::sidebarHeadingPaddingTop
        + QFontMetrics(headingFont).height() + tokens::sidebarHeadingPaddingBottom;

    rows_.clear();
    int y = tokens::sidebarPaddingV;

    auto addHeading = [&](const QString &label) {
        SidebarRow row;
        row.kind = SidebarRow::Heading;
        row.label = label;
        row.top = y;
        row.height = headingHeight;
        rows_.append(row);
        y += headingHeight;
    };
    auto addPlace = [&](const QString &label, Glyph glyph, const QString &path) {
        SidebarRow row;
        row.kind = SidebarRow::Place;
        row.label = label;
        row.glyph = glyph;
        row.path = path;
        row.top = y;
        row.height = tokens::sidebarItemHeight;
        rows_.append(row);
        y += tokens::sidebarItemHeight;
    };

    addHeading(QStringLiteral("الأماكن"));
    for (const Place &place : places_)
        addPlace(place.label, place.glyph, place.path);
    addHeading(QStringLiteral("الأجهزة"));
    for (const DeviceEntry &device : devices_)
        addPlace(device.label, Glyph::Disk, device.path);

    m_contentHeight = y + tokens::sidebarPaddingV;
    clampScroll();
}

// How far the list can be scrolled: the part of it that does not fit. A list
// shorter than the window does not scroll at all, and the offset never sits
// past the last row.
void Sidebar::clampScroll()
{
    const int overflow = qMax(0, m_contentHeight - height());
    if (m_scroll > overflow)
        m_scroll = overflow;
    if (m_scroll < 0)
        m_scroll = 0;
}

void Sidebar::wheelEvent(QWheelEvent *event)
{
    const int before = m_scroll;
    m_scroll -= event->angleDelta().y() / 2;
    clampScroll();
    if (m_scroll != before)
        update();
    event->accept();
}

int Sidebar::deviceCount() const
{
    int count = 0;
    bool inDevices = false;
    for (const SidebarRow &row : rows_) {
        if (row.kind == SidebarRow::Heading) {
            inDevices = (row.label == QStringLiteral("الأجهزة"));
            continue;
        }
        if (inDevices)
            ++count;
    }
    return count;
}

QString Sidebar::devicePath(int index) const
{
    int seen = 0;
    bool inDevices = false;
    for (const SidebarRow &row : rows_) {
        if (row.kind == SidebarRow::Heading) {
            inDevices = (row.label == QStringLiteral("الأجهزة"));
            continue;
        }
        if (inDevices && seen++ == index)
            return row.path;
    }
    return QString();
}

int Sidebar::placeCount() const
{
    int count = 0;
    for (const SidebarRow &row : rows_) {
        if (row.kind == SidebarRow::Heading)
            break;
        ++count;
    }
    return count;
}

void Sidebar::setCurrentPath(const QString &path)
{
    int best = -1;
    int bestLength = -1;
    for (int i = 0; i < rows_.size(); ++i) {
        const SidebarRow &row = rows_.at(i);
        if (row.kind != SidebarRow::Place || row.path.isEmpty())
            continue;
        const bool exact = (row.path == path);
        const bool inside = path.startsWith(row.path.endsWith(QLatin1Char('/')) ? row.path
                                                                               : row.path + QLatin1Char('/'));
        if ((exact || inside) && row.path.size() > bestLength) {
            best = i;
            bestLength = row.path.size();
        }
    }
    if (best != current_) {
        current_ = best;
        update();
    }
}

int Sidebar::rowAt(const QPoint &pos) const
{
    for (int i = 0; i < rows_.size(); ++i) {
        const SidebarRow &row = rows_.at(i);
        if (row.kind != SidebarRow::Place)
            continue;
        const QRect box(tokens::sidebarPaddingH, row.top - m_scroll,
                        width() - 2 * tokens::sidebarPaddingH, row.height);
        if (box.contains(pos))
            return i;
    }
    return -1;
}

void Sidebar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    // The window's bottom corner on this side.
    QPainterPath frame;
    const QRectF box(0, 0, width(), height());
    frame.moveTo(box.topLeft());
    frame.lineTo(box.right(), box.top());
    frame.lineTo(box.right(), box.bottom() - tokens::radiusWindow);
    frame.quadTo(box.bottomRight(),
                 QPointF(box.right() - tokens::radiusWindow, box.bottom()));
    frame.lineTo(box.left(), box.bottom());
    frame.closeSubpath();
    painter.setClipPath(frame);
    painter.fillPath(frame, tokens::sidebarBg);

    painter.setPen(QPen(tokens::sidebarBorder, 1));
    painter.drawLine(QPointF(0.5, 0), QPointF(0.5, height()));

    clampScroll();
    painter.save();
    painter.translate(0, -m_scroll);
    for (int i = 0; i < rows_.size(); ++i) {
        const SidebarRow &row = rows_.at(i);
        if (row.kind == SidebarRow::Heading) {
            painter.setFont(theme::arabicFont(tokens::fontSidebarHeading));
            painter.setPen(tokens::sidebarHeading);
            const QRect textRect(
                tokens::sidebarPaddingH + tokens::sidebarHeadingPaddingH,
                row.top + tokens::sidebarHeadingPaddingTop,
                width() - 2 * (tokens::sidebarPaddingH + tokens::sidebarHeadingPaddingH),
                row.height - tokens::sidebarHeadingPaddingTop - tokens::sidebarHeadingPaddingBottom);
            painter.setLayoutDirection(Qt::LeftToRight);
        painter.drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, row.label);
            continue;
        }

        const QRectF item(tokens::sidebarPaddingH, row.top, width() - 2 * tokens::sidebarPaddingH,
                          row.height);
        const bool selected = (i == current_);
        if (selected || i == hovered_) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(selected ? tokens::sidebarItemSelectedBg : tokens::cellHover);
            painter.drawRoundedRect(item, tokens::radiusSidebarItem, tokens::radiusSidebarItem);
        }

        bool muted = false;
        if (row.glyph == Glyph::Disk) {
            for (const DeviceEntry &device : devices_) {
                if (device.path == row.path && !device.mounted) {
                    muted = true;
                    break;
                }
            }
        }
        const QColor iconColor = selected ? tokens::sidebarItemSelectedFg
            : (muted ? tokens::disabledIcon : tokens::sidebarItemIcon);
        const QRectF iconBox(item.right() - tokens::sidebarItemPadding - tokens::sidebarItemIconSize,
                             item.top() + (item.height() - tokens::sidebarItemIconSize) / 2.0,
                             tokens::sidebarItemIconSize, tokens::sidebarItemIconSize);
        paintGlyph(painter, row.glyph, iconBox, iconColor);

        painter.setFont(theme::arabicFont(tokens::fontSidebarItem));
        painter.setPen(selected ? tokens::sidebarItemSelectedFg
                                : (muted ? tokens::sidebarHeading : tokens::sidebarItemText));
        const qreal textRight = iconBox.left() - tokens::sidebarItemGap;
        const QRectF textRect(item.left() + tokens::sidebarItemPadding, item.top(),
                              textRight - item.left() - tokens::sidebarItemPadding, item.height());
        painter.setLayoutDirection(Qt::LeftToRight);
        painter.drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, row.label);
    }
    painter.restore();
}

void Sidebar::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        const int index = rowAt(event->pos());
        if (index >= 0) {
            const SidebarRow &row = rows_.at(index);
            // A device row knows its own number, so a volume that is not
            // mounted yet can be asked for by index.
            int deviceIndex = 0;
            bool inDevices = false;
            for (int i = 0; i < rows_.size(); ++i) {
                if (rows_.at(i).kind == SidebarRow::Heading) {
                    inDevices = (rows_.at(i).label == QStringLiteral("الأجهزة"));
                    continue;
                }
                if (i == index) {
                    if (inDevices) {
                        Q_EMIT deviceActivated(deviceIndex);
                        return;
                    }
                    break;
                }
                if (inDevices)
                    ++deviceIndex;
            }
            Q_EMIT placeActivated(row.path);
            return;
        }
    }
    QWidget::mouseReleaseEvent(event);
}

void Sidebar::mouseMoveEvent(QMouseEvent *event)
{
    const int index = rowAt(event->pos());
    if (index != hovered_) {
        hovered_ = index;
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void Sidebar::leaveEvent(QEvent *event)
{
    if (hovered_ != -1) {
        hovered_ = -1;
        update();
    }
    QWidget::leaveEvent(event);
}

QSize Sidebar::sizeHint() const
{
    return QSize(tokens::sidebarWidth, 400);
}

} // namespace sakhr::fm
