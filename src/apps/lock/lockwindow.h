#pragma once

#include <QWidget>

#include "auth.h"

class QLabel;
class QLineEdit;
class QTimer;

namespace sakhr::lock {

// الشاشة المقفولة: an opaque window over everything, holding the keyboard and the
// pointer, and one way past it: the system saying the password is right.
//
// It does not keep a password, compare one, or remember one: the field is emptied
// the moment the verifier has the word. It does not invent a lockout either: the
// count of failed tries is a sentence, and the system's own policy is what
// decides whether a try is refused.
class LockWindow : public QWidget
{
    Q_OBJECT
public:
    explicit LockWindow(Authenticator *auth, QWidget *parent = nullptr);

    void setUser(const QString &user);
    QString user() const { return user_; }

    // ---- what the checks drive -------------------------------------------
    // The same path the Return key takes.
    void tryPassword(const QString &password);
    QString promptText() const;
    QString statusText() const;
    QString triesText() const;
    int failedTries() const { return failed_; }
    bool unlocked() const { return unlocked_; }
    // The field, so a check can prove it is emptied after a try.
    QString typedText() const;

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void changeEvent(QEvent *event) override;

private:
    void verify();
    void refused(const QString &words);
    void accepted();
    void holdGrabs();

    Authenticator *auth_ = nullptr;
    QString user_;
    QLineEdit *field_ = nullptr;
    QLabel *title_ = nullptr;
    QLabel *prompt_ = nullptr;
    QLabel *status_ = nullptr;
    QLabel *tries_ = nullptr;
    QTimer *grabTimer_ = nullptr;
    int failed_ = 0;
    bool unlocked_ = false;
};

} // namespace sakhr::lock
