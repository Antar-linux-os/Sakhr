#pragma once

#include <QString>

namespace sakhr::taskmanager {

// The window's own checks: real /proc numbers, the honest unknowns, and a real
// process ended. Returns 0 when everything passed.
int runSelfTest(const QString &root);

} // namespace sakhr::taskmanager
