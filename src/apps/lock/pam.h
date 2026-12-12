#pragma once

#include <memory>

#include "auth.h"

namespace sakhr::lock {

// The system's own verifier. Compiled only where PAM is installed; the factory
// returns null where it is not, so a build without PAM cannot pretend to lock.
std::unique_ptr<Authenticator> makePamAuthenticator(const QString &service);

} // namespace sakhr::lock
