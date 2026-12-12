#pragma once

#include <QString>

namespace sakhr::lock {

// Drives the locked screen through a fake authenticator: the state machine, the
// words, the emptied field, and the fact that Esc is not a way out. It does not
// and cannot prove that PAM says yes to a real password.
int runSelfTest(const QString &workDir);

} // namespace sakhr::lock
