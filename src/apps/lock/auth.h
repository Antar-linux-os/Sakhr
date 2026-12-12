#pragma once

#include <QString>

namespace sakhr::lock {

// What the system said about a password. Nothing here keeps the password: it
// arrives, it is handed to the verifier, and it is dropped.
struct Verdict
{
    bool accepted = false;
    // Why it was refused, in the words the screen shows. Empty when accepted.
    QString words;
};

// The one thing a lock screen needs from the system. Implemented by PAM where
// PAM exists, and by a fake in the checks, so the screen's own behaviour can be
// driven without a real account.
class Authenticator
{
public:
    virtual ~Authenticator() = default;
    virtual Verdict verify(const QString &user, const QString &password) = 0;
    // Whether this authenticator can verify at all. A build with no PAM on the
    // machine answers false, and the screen says so instead of pretending.
    virtual bool available() const = 0;
};

// The checks' authenticator: one word is right, and it counts how many times it
// was asked so a check can prove the password reached it.
class FakeAuthenticator : public Authenticator
{
public:
    explicit FakeAuthenticator(const QString &rightWord) : right_(rightWord) {}
    Verdict verify(const QString &user, const QString &password) override
    {
        Q_UNUSED(user);
        ++asked_;
        if (password == right_)
            return Verdict{true, QString()};
        return Verdict{false, QStringLiteral("كلمة السر غلط.")};
    }
    bool available() const override { return true; }
    int asked() const { return asked_; }

private:
    QString right_;
    int asked_ = 0;
};

} // namespace sakhr::lock
