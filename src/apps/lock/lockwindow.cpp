#include "lockwindow.h"

#include <QCloseEvent>
#include <QFont>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMetaObject>
#include <QPainter>
#include <QTimer>
#include <QVBoxLayout>

#include <thread>

#include "core/arabiccount.h"
#include "core/theme.h"
#include "ui/alignment.h"

namespace sakhr::lock {
namespace {

// The locked screen is the one place in this desktop that is not the pane's
// light grey: it is a dark, opaque surface, because it must not show what is
// behind it and because a person should know at a glance that the machine is
// locked. Opaque from the first paint, not a translucent panel over a desktop
// this hardware cannot blur.
const QColor lockBg{0x1b, 0x1d, 0x20};
const QColor lockTitle{0xf1, 0xf2, 0xf4};
const QColor lockBody{0xa8, 0xae, 0xb6};
// The refusal is the one thing a person must be able to read after a wrong try,
// so it is the brightest thing on this screen after the title. The muted red it
// replaces measured 7.2:1 here, dimmer than the body text around it; on a SiS
// card and whatever monitor is attached that is the difference between reading it
// and seeing nothing. This measures 9.8:1.
const QColor lockWrong{0xff, 0xb3, 0xa3};
// The count of failed tries is the same message in a lower voice: the same warm
// hue, less light, still clear of the body text at 7.9:1.
const QColor lockTries{0xd6, 0xa7, 0x9b};
const QColor fieldBg{0x24, 0x27, 0x2b};
// The field is the only thing on this screen that can be typed into, so its edge
// has to be visible: the fill alone measured 1.1:1 against the surface around it,
// which on this hardware means a person sees a title, a sentence and a void, and
// only a blinking caret to say where the typing goes. The edge measures 4.2:1, and
// it is two pixels wide because a one-pixel line on a 2006 panel is a suggestion.
const QColor fieldBorder{0x78, 0x80, 0x8a};

QLabel *words(const QString &content, int size, const QColor &colour,
              QFont::Weight weight = QFont::Normal)
{
    auto *label = new QLabel(content);
    label->setFont(theme::arabicFont(size, weight));
    QPalette palette = label->palette();
    palette.setColor(QPalette::WindowText, colour);
    label->setPalette(palette);
    label->setAlignment(sakhr::ui::rightMiddle());
    return label;
}

} // namespace

LockWindow::LockWindow(Authenticator *auth, QWidget *parent)
    : QWidget(parent), auth_(auth)
{
    setLayoutDirection(Qt::RightToLeft);
    // Opaque from the first paint: the palette and the auto-fill both say so, and
    // paintEvent fills the whole rectangle before anything else is drawn.
    setAutoFillBackground(true);
    QPalette palette = this->palette();
    palette.setColor(QPalette::Window, lockBg);
    palette.setColor(QPalette::WindowText, lockTitle);
    setPalette(palette);
    setCursor(Qt::BlankCursor);

    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                   | Qt::X11BypassWindowManagerHint);
    setWindowState(Qt::WindowFullScreen);
    setFocusPolicy(Qt::StrongFocus);

    auto *column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);
    column->addStretch(3);

    title_ = words(QStringLiteral("صخر مقفول"), 30, lockTitle, QFont::DemiBold);
    title_->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    column->addWidget(title_);

    column->addSpacing(6);
    prompt_ = words(QString(), 14, lockBody);
    prompt_->setObjectName(QStringLiteral("promptLine"));
    prompt_->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    column->addWidget(prompt_);

    column->addSpacing(18);
    auto *fieldRow = new QHBoxLayout();
    fieldRow->addStretch(1);
    field_ = new QLineEdit();
    field_->setObjectName(QStringLiteral("passwordField"));
    field_->setEchoMode(QLineEdit::Password);
    field_->setFont(theme::arabicFont(16));
    field_->setFixedWidth(320);
    field_->setFixedHeight(40);
    // AlignAbsolute, because plain AlignRight mirrors to the visual left under an
    // RTL layout; a password typed into a field whose caret sits at the wrong end
    // is a password a person cannot see themselves typing.
    field_->setLayoutDirection(Qt::RightToLeft);
    field_->setAlignment(Qt::AlignRight | Qt::AlignVCenter | Qt::AlignAbsolute);
    field_->setStyleSheet(QStringLiteral(
                              "QLineEdit { background: %1; border: 2px solid %2; border-radius: 6px;"
                              " color: %3; }")
                              .arg(fieldBg.name(), fieldBorder.name(), lockTitle.name()));
    connect(field_, &QLineEdit::returnPressed, this, [this]() { verify(); });
    fieldRow->addWidget(field_);
    fieldRow->addStretch(1);
    column->addLayout(fieldRow);

    column->addSpacing(14);
    status_ = words(QString(), 13, lockWrong);
    status_->setObjectName(QStringLiteral("statusLine"));
    status_->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    column->addWidget(status_);
    tries_ = words(QString(), 12, lockTries);
    tries_->setObjectName(QStringLiteral("triesLine"));
    tries_->setAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
    column->addWidget(tries_);
    column->addStretch(4);

    // A grab can be taken away by another client or by the server; the lock is
    // only a lock while it holds them, so it asks again.
    grabTimer_ = new QTimer(this);
    grabTimer_->setInterval(1000);
    connect(grabTimer_, &QTimer::timeout, this, [this]() { holdGrabs(); });
    grabTimer_->start();

    setUser(QString());
}

void LockWindow::setUser(const QString &user)
{
    // The name is for the system's verifier and for nothing else: a lock screen
    // does not need to tell a person who they are, and the owner of this machine
    // has one standing rule about his name appearing on things.
    user_ = user;
    if (prompt_)
        prompt_->setText(QStringLiteral("اكتب كلمة السر"));
    if (field_)
        field_->setFocus(Qt::OtherFocusReason);
}

QString LockWindow::promptText() const
{
    return prompt_ ? prompt_->text() : QString();
}

QString LockWindow::statusText() const
{
    return status_ ? status_->text() : QString();
}

QString LockWindow::triesText() const
{
    return tries_ ? tries_->text() : QString();
}

QString LockWindow::typedText() const
{
    return field_ ? field_->text() : QString();
}

void LockWindow::tryPassword(const QString &password)
{
    if (unlocked_ || !field_)
        return;
    // The checks and the Return key take the same road: the word goes into the
    // field, and the field hands it over and empties itself.
    field_->setText(password);
    verify();
}

void LockWindow::verify()
{
    if (unlocked_ || !field_ || !auth_)
        return;
    const QString typed = field_->text();
    // The field is emptied before the answer comes back: the screen never holds a
    // password while it waits.
    field_->clear();
    if (typed.isEmpty())
        return;
    if (!auth_->available()) {
        refused(QStringLiteral("مفيش نظام حساب على الجهاز ده، فمش هقدر أتحقق من كلمة السر."));
        return;
    }
    Authenticator *auth = auth_;
    const QString user = user_;
    // The system's verifier can take a moment; the screen must not freeze while it
    // does, and the grab must keep being held meanwhile.
    std::thread([this, auth, user, typed]() {
        const Verdict verdict = auth->verify(user, typed);
        QMetaObject::invokeMethod(this, [this, verdict]() {
            if (verdict.accepted)
                accepted();
            else
                refused(verdict.words.isEmpty() ? QStringLiteral("كلمة السر غلط.")
                                                : verdict.words);
        }, Qt::QueuedConnection);
    }).detach();
}

void LockWindow::refused(const QString &words_)
{
    ++failed_;
    if (status_)
        status_->setText(words_);
    if (tries_) {
        tries_->setText(arabic::counted(failed_, arabic::Counted{QStringLiteral("محاولة واحدة فشلت"),
                                                                 QStringLiteral("محاولتان فشلتا"),
                                                                 QStringLiteral("محاولات فشلت"),
                                                                 QStringLiteral("محاولة فشلت"),
                                                                 QStringLiteral("محاولة فشلت")},
                                        true));
    }
    if (field_)
        field_->setFocus(Qt::OtherFocusReason);
    holdGrabs();
}

void LockWindow::accepted()
{
    unlocked_ = true;
    if (grabTimer_)
        grabTimer_->stop();
    releaseKeyboard();
    releaseMouse();
    close();
}

void LockWindow::holdGrabs()
{
    if (unlocked_)
        return;
    if (!keyboardGrabber())
        grabKeyboard();
    if (!mouseGrabber())
        grabMouse();
    if (field_ && !field_->hasFocus())
        field_->setFocus(Qt::OtherFocusReason);
}

void LockWindow::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    // The whole surface, first, opaque: nothing behind this window is ever shown,
    // not even for one frame.
    QPainter painter(this);
    painter.fillRect(rect(), lockBg);
}

void LockWindow::keyPressEvent(QKeyEvent *event)
{
    // Esc is not a way out. Nothing is: the only exit is the system saying yes.
    if (event->key() == Qt::Key_Escape) {
        event->accept();
        return;
    }
    QWidget::keyPressEvent(event);
}

void LockWindow::closeEvent(QCloseEvent *event)
{
    if (!unlocked_) {
        event->ignore();
        return;
    }
    QWidget::closeEvent(event);
}

void LockWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    holdGrabs();
}

void LockWindow::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::ActivationChange && isVisible() && !unlocked_)
        holdGrabs();
}

} // namespace sakhr::lock
