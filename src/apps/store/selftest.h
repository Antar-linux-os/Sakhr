#pragma once

#include <QString>

namespace sakhr::store {

// The store's own checks: apk's text in, the same decisions out, against a
// stand-in apk so none of it needs a package manager or root.
int runSelfTest(const QString &root);

} // namespace sakhr::store
