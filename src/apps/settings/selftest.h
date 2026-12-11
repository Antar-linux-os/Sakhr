#pragma once

#include <QString>

namespace sakhr::settings {

// Runs the headless check in `root` (a throwaway directory), prints one line per
// check and returns 0 when every one passed. A stranger can run it:
//
//   sakhr-settings-app --selftest /tmp/sakhr-settings-check
//
int runSelfTest(const QString &root);

} // namespace sakhr::settings
