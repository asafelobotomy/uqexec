// Tells GameMode a Windows game is running, so uQ's scheduler (scdr) gives the game, and every
// Wine process under its sandbox, the game priority and can switch to its gaming scheduler.
// Only for menu entries in the Game category, and only when GameMode is installed;
// UQEXEC_GAMEMODE=0 turns it off.
#pragma once

#include <QStringList>

namespace uqexec {

/// busctl's arguments for GameMode's `method` ("RegisterGame", "UnregisterGame") on `pid`.
QStringList gameModeArgs(const QString &method, qint64 pid);
/// Registers `pid` (the sandbox: scdr follows its whole tree). True when it was asked to.
bool registerGame(qint64 pid);
void unregisterGame(qint64 pid);

} // namespace uqexec
