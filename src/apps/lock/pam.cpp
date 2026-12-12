#include "pam.h"

#ifdef SAKHR_HAVE_PAM

#include <security/pam_appl.h>

#include <QByteArray>

namespace sakhr::lock {
namespace {

// PAM wants a C callback, so the password is carried in this struct and nowhere
// else, for as long as the one call takes.
struct Conversation
{
    QByteArray password;
    bool answered = false;
};

int talk(int count, const struct pam_message **messages, struct pam_response **responses, void *data)
{
    auto *conversation = static_cast<Conversation *>(data);
    if (count <= 0 || !conversation)
        return PAM_CONV_ERR;
    auto *answers = static_cast<struct pam_response *>(calloc(size_t(count), sizeof(struct pam_response)));
    if (!answers)
        return PAM_BUF_ERR;
    for (int i = 0; i < count; ++i) {
        if (messages[i]->msg_style == PAM_PROMPT_ECHO_OFF && !conversation->answered) {
            answers[i].resp = strdup(conversation->password.constData());
            conversation->answered = true;
        } else if (messages[i]->msg_style == PAM_PROMPT_ECHO_ON) {
            answers[i].resp = nullptr; // the user name is already set on the handle
        }
    }
    *responses = answers;
    return PAM_SUCCESS;
}

class PamAuthenticator : public Authenticator
{
public:
    explicit PamAuthenticator(const QString &service) : service_(service) {}

    Verdict verify(const QString &user, const QString &password) override
    {
        Conversation conversation;
        conversation.password = password.toUtf8();
        struct pam_conv conv = {talk, &conversation};
        pam_handle_t *handle = nullptr;
        const QByteArray name = user.toUtf8();
        int status = pam_start(service_.toUtf8().constData(), name.constData(), &conv, &handle);
        if (status != PAM_SUCCESS) {
            if (handle)
                pam_end(handle, status);
            return Verdict{false, QStringLiteral("مش قادر أكلم نظام الحساب على الجهاز ده.")};
        }
        status = pam_authenticate(handle, PAM_SILENT);
        // The password is dropped here, whether the answer was yes or no.
        conversation.password.fill('\0');
        const int account = status == PAM_SUCCESS ? pam_acct_mgmt(handle, PAM_SILENT) : status;
        pam_end(handle, account);
        if (account == PAM_SUCCESS)
            return Verdict{true, QString()};
        return Verdict{false, QStringLiteral("كلمة السر غلط.")};
    }

    bool available() const override { return true; }

private:
    QString service_;
};

} // namespace

std::unique_ptr<Authenticator> makePamAuthenticator(const QString &service)
{
    return std::make_unique<PamAuthenticator>(service);
}

} // namespace sakhr::lock

#else

namespace sakhr::lock {

std::unique_ptr<Authenticator> makePamAuthenticator(const QString &service)
{
    Q_UNUSED(service);
    return nullptr;
}

} // namespace sakhr::lock

#endif
