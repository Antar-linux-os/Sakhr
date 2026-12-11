#pragma once

#include <QString>

namespace sakhr {

enum class SessionAction {
    Lock,
    Shutdown,
    Reboot,
};

// The command this machine would run for the action, as one line, or empty when
// this machine has nothing that can do it. The build prints it through
// --session-dry-run, so what a click would run is checkable without a CI runner
// shutting itself down.
QString sessionCommand(SessionAction action);

// What the action is called on the screen.
QString sessionActionName(SessionAction action);

// Runs it detached. False with a sentence in *error when this machine cannot.
bool runSessionAction(SessionAction action, QString *error);

} // namespace sakhr
