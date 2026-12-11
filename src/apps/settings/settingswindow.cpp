#include "settingswindow.h"

#include <QFontMetrics>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "core/assets.h"
#include "core/settingsstore.h"
#include "core/theme.h"
#include "pages.h"
#include "tokens.h"
#include "ui/frame.h"

namespace sakhr::settings {
namespace {

struct Category
{
    QString label;
    sakhr::Glyph glyph;
};

const QVector<Category> &categories()
{
    static const QVector<Category> list = {
        {QStringLiteral("عام"), sakhr::Glyph::Sun},
        {QStringLiteral("المظهر"), sakhr::Glyph::Contrast},
        {QStringLiteral("الشاشة"), sakhr::Glyph::Desktop},
        {QStringLiteral("الشبكة"), sakhr::Glyph::Globe},
        {QStringLiteral("الحساب"), sakhr::Glyph::Person},
        // Not in the concept's five, and added for a reason the plan names: the
        // About page, which has to say which Qt and which libfm-qt are running.
        // It sits below a hairline so the five the concept draws stay five, and
        // it wears the interface's own logo, the same file the panel and the
        // start menu draw, instead of a glyph.
        {QStringLiteral("عن صخر"), sakhr::Glyph::Palm},
    };
    return list;
}

} // namespace

// ---- CategoryList -----------------------------------------------------------

CategoryList::CategoryList(QWidget *parent)
    : QWidget(parent)
{
    setFixedWidth(tokens::sidebarWidth);
    setMouseTracking(true);

    const QFontMetrics metrics(theme::arabicFont(tokens::fontRowLabel));
    int y = tokens::panePaddingV;
    const QVector<Category> &list = categories();
    for (int i = 0; i < list.size(); ++i) {
        Row row;
        row.label = list.at(i).label;
        row.glyph = list.at(i).glyph;
        row.logo = (list.at(i).label == QStringLiteral("عن صخر"));
        row.separated = row.logo;
        if (row.separated)
            y += 10;
        row.top = y;
        row.height = tokens::categoryItemHeight;
        rows_.append(row);
        y += tokens::categoryItemHeight;
    }
    Q_UNUSED(metrics);
}

int CategoryList::count() const
{
    return rows_.size();
}

QString CategoryList::label(int index) const
{
    return index >= 0 && index < rows_.size() ? rows_.at(index).label : QString();
}

void CategoryList::setCurrentIndex(int index)
{
    if (index < 0 || index >= rows_.size() || index == current_)
        return;
    current_ = index;
    update();
}

int CategoryList::rowAt(const QPoint &pos) const
{
    for (int i = 0; i < rows_.size(); ++i) {
        const Row &row = rows_.at(i);
        const QRect box(7, row.top, width() - 14, row.height);
        if (box.contains(pos))
            return i;
    }
    return -1;
}

void CategoryList::paintEvent(QPaintEvent *)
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

    for (int i = 0; i < rows_.size(); ++i) {
        const Row &row = rows_.at(i);
        if (row.separated) {
            painter.setPen(QPen(tokens::rowDivider, 1));
            painter.drawLine(QPointF(7, row.top - 5.5), QPointF(width() - 7, row.top - 5.5));
        }
        const QRectF item(7, row.top, width() - 14, row.height);
        const bool selected = (i == current_);
        if (selected || i == hovered_) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(selected ? tokens::sidebarItemSelectedBg : tokens::noteBg);
            painter.drawRoundedRect(item, tokens::radiusField, tokens::radiusField);
        }

        const QColor iconColour = selected ? tokens::sidebarItemSelectedFg : tokens::sidebarItemIcon;
        const QRectF iconBox(item.right() - tokens::categoryItemPadding - tokens::categoryItemIcon,
                             item.top() + (item.height() - tokens::categoryItemIcon) / 2.0,
                             tokens::categoryItemIcon, tokens::categoryItemIcon);
        if (row.logo) {
            // His mark, from data/logo.png, at the largest size this row can
            // carry: its fronds close up at the icons' 14, the same reason the
            // panel draws it at 30 where the token says 26.
            const int side = qRound(tokens::categoryItemIcon * 1.15);
            const QPointF corner(iconBox.center().x() - side / 2.0,
                                 iconBox.center().y() - side / 2.0);
            painter.drawPixmap(corner, assets::logo(side, iconColour));
        } else {
            paintGlyph(painter, row.glyph, iconBox, iconColour);
        }

        painter.setFont(theme::arabicFont(tokens::fontRowLabel));
        painter.setPen(selected ? tokens::sidebarItemSelectedFg : tokens::sidebarItemText);
        const qreal textRight = iconBox.left() - tokens::categoryItemGap;
        const QRectF textRect(item.left() + tokens::categoryItemPadding, item.top(),
                              textRight - item.left() - tokens::categoryItemPadding, item.height());
        painter.drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, row.label);
    }
}

void CategoryList::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        const int index = rowAt(event->pos());
        if (index >= 0) {
            setCurrentIndex(index);
            Q_EMIT activated(index);
            return;
        }
    }
    QWidget::mouseReleaseEvent(event);
}

void CategoryList::mouseMoveEvent(QMouseEvent *event)
{
    const int index = rowAt(event->pos());
    if (index != hovered_) {
        hovered_ = index;
        update();
    }
    QWidget::mouseMoveEvent(event);
}

void CategoryList::leaveEvent(QEvent *event)
{
    if (hovered_ != -1) {
        hovered_ = -1;
        update();
    }
    QWidget::leaveEvent(event);
}

// ---- SettingsWindow ---------------------------------------------------------

SettingsWindow::SettingsWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("الإعدادات — صخر"));
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setLayoutDirection(Qt::RightToLeft);
    // The window takes the focus when it opens, so no control wears a focus
    // ring until someone reaches it with the keyboard.
    setFocusPolicy(Qt::StrongFocus);
    resize(tokens::windowWidth, tokens::windowHeight);

    store_ = new sakhr::SettingsStore(this);

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(tokens::windowBorder, tokens::windowBorder, tokens::windowBorder,
                              tokens::windowBorder);
    outer->setSpacing(0);

    title_ = new sakhr::ui::TitleBar(QStringLiteral("الإعدادات — المظهر"), this);
    connect(title_, &sakhr::ui::TitleBar::closeClicked, this, &QWidget::close);
    connect(title_, &sakhr::ui::TitleBar::minimizeClicked, this, &QWidget::showMinimized);
    connect(title_, &sakhr::ui::TitleBar::maximizeClicked, this, [this]() {
        if (isMaximized())
            showNormal();
        else
            showMaximized();
    });

    categories_ = new CategoryList(this);
    pages_ = new QStackedWidget(this);
    // The pages ask for the height they need, and the window is sized to the
    // tallest of them, so no page is ever squeezed into slivers. See tokens.h:
    // the concept's 330 is not enough for Arabic line boxes at these sizes.
    pages_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    // The stack is in the category list's order: عام، المظهر، الشاشة، الشبكة،
    // الحساب، then عن صخر.
    general_ = new GeneralPage(store_, pages_);
    appearance_ = new AppearancePage(store_, pages_);
    about_ = new AboutPage(pages_);
    pages_->addWidget(general_);                                          // 0 عام
    pages_->addWidget(appearance_);                                       // 1 المظهر
    screen_ = new ScreenPage(pages_);
    pages_->addWidget(screen_);                                           // 2 الشاشة
    network_ = new NetworkPage(pages_);
    pages_->addWidget(network_);                                          // 3 الشبكة
    account_ = new AccountPage(store_, pages_);
    pages_->addWidget(account_);                                          // 4 الحساب
    pages_->addWidget(about_);                                            // 5 عن صخر

    auto *body = new QHBoxLayout();
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(0);
    // RTL: the first widget lands on the right, so the list is on the right and
    // the pane takes the rest, as the concept has them.
    body->addWidget(categories_);
    body->addWidget(pages_, 1);

    outer->addWidget(title_);
    outer->addLayout(body, 1);

    connect(categories_, &CategoryList::activated, this, &SettingsWindow::showCategory);
    showCategory(1); // المظهر, the page the concept draws
}

void SettingsWindow::showCategory(int index)
{
    if (index < 0 || index >= categories_->count())
        return;
    categories_->setCurrentIndex(index);
    pages_->setCurrentIndex(index);
    pageTitle_ = categories_->label(index);
    title_->setTitle(QStringLiteral("الإعدادات — ") + pageTitle_);
}

int SettingsWindow::categoryCount() const
{
    return categories_->count();
}

QString SettingsWindow::categoryLabel(int index) const
{
    return categories_->label(index);
}

QWidget *SettingsWindow::pageAt(int index) const
{
    return index >= 0 && index < pages_->count() ? pages_->widget(index) : nullptr;
}

QString SettingsWindow::windowTitleText() const
{
    return title_ ? title_->title() : QString();
}

QString SettingsWindow::pageTitle() const
{
    return pageTitle_;
}

void SettingsWindow::paintEvent(QPaintEvent *)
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

} // namespace sakhr::settings
