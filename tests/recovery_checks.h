#pragma once
class Window;
namespace RecoveryChecks {
void choose(Window &window, const char *button);
void restart();
void sessionFailure();
void discardWithSessionFailure();
void quitRoutes();
void tabClose();
void discard();
void saveCopy();
} // namespace RecoveryChecks
