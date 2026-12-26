// An app's process room: one PID namespace that every sandboxed run of the app joins.
//
// Without it a Windows app saw every program of the session in /proc (names and command lines)
// and could signal them: stop the browser, the shell, anything of yours. A PID namespace per run
// would fix that and break Wine, which keeps one wineserver per prefix and tells its programs
// apart by process id: a second run of the app must be in the same namespace as the first
// (Bottles #4892 is what happens otherwise). And a namespace ends, with everything in it, when
// its first program does, while a Windows launcher often starts the real program and leaves.
//
// So the room has a keeper: a bwrap of its own (it sees /usr and nothing else) running
// uqexec-hold, started by the first run and left behind by it. Every run then goes in with
// bwrap's --userns and --pidns, exactly as before in every other way. The keeper leaves when
// the room has been empty for 20 seconds.
#pragma once

#include "apprecord.h"

#include <QString>
#include <QStringList>

namespace uqexec {

struct PidSpace {
    int userFd = -1; // the keeper's user namespace (it owns the PID namespace)
    int pidFd = -1;
    bool valid() const { return userFd >= 0 && pidFd >= 0; }
    /// Closes both (after bwrap has started: it has its own copies).
    void close();

    /// The room of `app`, made now when it has none. Not valid, and `why` says so, when it
    /// can't be made; UQEXEC_PIDSPACE=0 turns it off.
    static PidSpace join(const AppRecord &app, QString *why = nullptr);

    /// bwrap's arguments for a keeper whose record is in `dir`.
    static QStringList keeperArgs(const QString &dir, const QString &hold, int idle);
    /// Where a room's record is kept: outside every sandbox, gone at logout.
    static QString dirFor(const QString &appId);
};

} // namespace uqexec
