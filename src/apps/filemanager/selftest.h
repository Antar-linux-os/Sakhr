#pragma once

#include <QString>

namespace sakhr::fm {

// The headless check the CI runs: it drives the window through the same
// shortcuts a person presses and asserts what happened on disk. Returns 0 when
// every step passed.
int runSelfTest(const QString &root);

} // namespace sakhr::fm
