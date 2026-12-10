#include "installer.h"
#include "certstore.h"
#include "localcert.h"
#include "config.h"
#include "desktop.h"
#include "discover.h"
#include "icons.h"
#include "lnk.h"
#include "paths.h"
#include "peinfo.h"
#include "runner.h"

#include <QDateTime>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>

namespace uqexec {

Installer::Installer(QObject *parent) : QObject(parent)
{
    connect(&m_session, &Session::output, this, &Installer::output);
    connect(&m_session, &Session::finished, this, [this](int code, const QString &e) {
        if (m_step == 1)
            bootDone(code, e);
        else if (m_step == 2)
            installerDone(code, e);
    });
}

void Installer::start(const QString &file, const InstallOptions &opt)
{
    m_file = QFileInfo(file).absoluteFilePath();
    m_opt = opt;
    m_running = true;
    m_step = 0;
    const ExeInfo info = inspectExe(m_file);
    if (!info.isWindows) {
        fail(QStringLiteral("%1 is not a Windows program or installer").arg(QFileInfo(file).fileName()));
        return;
    }
    const Config cfg = Config::load();
    m_app = AppRecord();
    m_app.name = opt.name.isEmpty() ? info.displayName : opt.name;
    m_app.id = AppRecord::freeId(opt.id.isEmpty() ? m_app.name : opt.id);
    m_app.runner = isRunner(opt.runner) ? opt.runner : cfg.runner;
    m_app.perms = cfg.perms;
    m_app.source = m_file;
    m_app.created = QDateTime::currentDateTime().toString(Qt::ISODate);
    QString err;
    if (!m_app.save(&err)) {
        fail(err);
        return;
    }
    emit stage(QStringLiteral("prefix"), QStringLiteral("Preparing a Windows folder for %1").arg(m_app.name));
    m_step = 1;
    if (!m_session.start(m_app, toolCommand(m_app, QStringLiteral("boot")), QStringLiteral("prefix"), &err))
        fail(err);
}

void Installer::bootDone(int code, const QString &error)
{
    if (!error.isEmpty() || code != 0) {
        fail(error.isEmpty() ? QStringLiteral("Wine could not set up the app's Windows folder (exit %1)").arg(code) : error);
        return;
    }
    m_before = snapshot(m_app.prefix());
    m_namesBefore = uninstallNames(m_app.prefix());
    m_rootsBefore = wineRoots(m_app.prefix()).keys(); // Linux's own, which Wine copied in
    if (m_opt.portable || !inspectExe(m_file).installer) {
        // A program on its own: it gets its own folder on the C: drive.
        const QString dir = m_app.prefix() + QStringLiteral("/drive_c/Program Files/") + m_app.name;
        const QString dest = dir + u'/' + QFileInfo(m_file).fileName();
        QDir().mkpath(dir);
        if (!QFile::copy(m_file, dest)) {
            fail(QStringLiteral("could not copy %1 into the app").arg(QFileInfo(m_file).fileName()));
            return;
        }
        collect();
        return;
    }
    emit stage(QStringLiteral("installer"), QStringLiteral("Running the installer. Follow its windows; this card updates when it ends."));
    m_step = 2;
    QString err;
    if (!m_session.start(m_app, installerCommand(m_app, m_file, m_opt.args), QStringLiteral("install"), &err))
        fail(err);
}

void Installer::installerDone(int code, const QString &error)
{
    if (!error.isEmpty()) {
        fail(error);
        return;
    }
    // Many installers exit non-zero after a successful install (a reboot request is 3010), so
    // the result is judged by what they left behind.
    if (code != 0)
        emit output(QStringLiteral("The installer ended with code %1; looking at what it installed.").arg(code));
    collect();
}

// The name the installer registered (its Uninstall entry), when the person gave none: the
// file name of an .msi or an unlabelled setup.exe ("7z2409-x64") says less. The app's folder
// moves to the new id; nothing runs in it between the installer and the menu entries.
void Installer::takeRegisteredName()
{
    if (!m_opt.name.isEmpty())
        return;
    QStringList added;
    for (const QString &n : uninstallNames(m_app.prefix()))
        if (!m_namesBefore.contains(n))
            added.append(n);
    const QString name = pickProductName(added, m_app.name);
    if (name.isEmpty() || name == m_app.name)
        return;
    const QString id = m_opt.id.isEmpty() ? AppRecord::freeId(name) : m_app.id;
    if (id != m_app.id && !QDir().rename(m_app.dir(), appDir(id)))
        return;
    m_app.id = id;
    m_app.name = name;
}

void Installer::collect()
{
    m_step = 3;
    takeRegisteredName();
    emit stage(QStringLiteral("entries"), QStringLiteral("Adding %1 to the app menu").arg(m_app.name));
    const QList<Found> found = findPrograms(m_app.prefix(), m_before);
    if (found.isEmpty()) {
        qWarning("[UQEXEC-004] the installer for %s left no program to add to the menu", qPrintable(m_app.id));
        fail(QStringLiteral("The installer finished, but no program was found to add to the menu."));
        return;
    }
    // Shortcuts: every one the installer made. No shortcuts: only the biggest new program.
    const int take = found.first().shortcut ? int(found.size()) : 1;
    for (int i = 0; i < take && i < found.size(); ++i) {
        Entry e = found.at(i).entry;
        // A lone program with no shortcut of its own (a portable .exe) is the app: it takes the
        // app's name, not its file name ("notepad").
        if (!found.at(i).shortcut && take == 1)
            e.name = m_app.name;
        e.icon = QStringLiteral("uqexec-%1-%2").arg(m_app.id).arg(m_app.entries.size());
        QString iconError;
        if (!installIcon(found.at(i).iconSource, found.at(i).iconIndex, e.icon, &iconError)) {
            emit output(QStringLiteral("No icon for %1: %2").arg(e.name, iconError));
            e.icon.clear();
        }
        m_app.entries.append(e);
    }
    QString err;
    if (!m_app.save(&err) || !writeDesktopFiles(m_app, &err)) {
        fail(err);
        return;
    }
    // Roots the installer added are the app's: say so once (certstore.h).
    writeKnownRoots(m_app, m_rootsBefore);
    noticeNewRoots(m_app);
    m_running = false;
    m_step = 4;
    emit stage(QStringLiteral("done"), QStringLiteral("%1 is in your app menu").arg(m_app.name));
    emit finished(true, m_app.id, QString());
}

void Installer::fail(const QString &error)
{
    const bool cancelled = error == QLatin1String("cancelled");
    if (!cancelled && m_step != 3)
        qWarning("[UQEXEC-003] installing %s failed: %s", qPrintable(m_file), qPrintable(error));
    // Nothing usable came of it: the half-made app goes to the trash, not to a menu.
    if (!m_app.id.isEmpty() && m_app.entries.isEmpty() && QFileInfo::exists(m_app.dir()))
        removeApp(m_app);
    m_running = false;
    m_step = 0;
    emit finished(false, QString(), cancelled ? QStringLiteral("Install cancelled.") : error);
}

void Installer::cancel()
{
    if (!m_running)
        return;
    if (m_session.isRunning())
        m_session.cancel();
    else
        fail(QStringLiteral("cancelled"));
}

bool Installer::installBlocking(const QString &file, const InstallOptions &opt, AppRecord *out, QString *error,
                                const std::function<void(const QString &)> &onLine)
{
    Installer inst;
    QEventLoop loop;
    bool ok = false;
    if (onLine) {
        connect(&inst, &Installer::output, &inst, onLine);
        connect(&inst, &Installer::stage, &inst, [&](const QString &, const QString &t) { onLine(t); });
    }
    connect(&inst, &Installer::finished, &loop, [&](bool done, const QString &, const QString &e) {
        ok = done;
        if (error) *error = e;
        loop.quit();
    });
    inst.start(file, opt);
    if (inst.isRunning())
        loop.exec();
    if (out) *out = inst.app();
    return ok;
}

int addEntry(AppRecord &app, const QString &exeOrLnk, const QString &wanted, QString *error)
{
    // A shortcut (.lnk) adds what it points at, with its arguments and folder, named after it.
    QString exe = exeOrLnk, name = wanted, args, workDir;
    if (exeOrLnk.endsWith(QLatin1String(".lnk"), Qt::CaseInsensitive)) {
        const Shortcut sc = readShortcut(windowsToUnix(app.prefix(), exeOrLnk));
        if (!sc.ok) {
            if (error) *error = QStringLiteral("%1 doesn't point at a program").arg(exeOrLnk);
            return -1;
        }
        exe = sc.target;
        args = sc.args;
        workDir = sc.workDir;
        if (name.isEmpty())
            name = QFileInfo(exeOrLnk).completeBaseName();
    }
    const QString path = windowsToUnix(app.prefix(), exe);
    if (path.isEmpty() || !QFileInfo(path).isFile()) {
        if (error) *error = QStringLiteral("no program at %1").arg(exe);
        return -1;
    }
    Entry e;
    const ExeInfo info = inspectExe(path);
    e.name = !name.isEmpty() ? name : !info.description.isEmpty() ? info.description : QFileInfo(path).completeBaseName();
    e.exe = isInside(path, app.prefix()) ? unixToWindows(app.prefix(), path) : path;
    e.args = args;
    e.workDir = workDir;
    e.category = guessCategory(e.name);
    e.icon = QStringLiteral("uqexec-%1-%2").arg(app.id).arg(app.entries.size());
    if (!installIcon(path, 0, e.icon))
        e.icon.clear();
    app.entries.append(e);
    if (!app.save(error) || !writeDesktopFiles(app, error))
        return -1;
    return int(app.entries.size() - 1);
}

bool removeApp(const AppRecord &app, QString *error)
{
    if (app.id.isEmpty() || !isInside(app.dir(), appsDir()) || app.dir() == appsDir()) {
        if (error) *error = QStringLiteral("refusing to remove %1").arg(app.dir());
        return false;
    }
    removeDesktopFiles(app.id);
    // Its local HTTPS root key (localcert.h) goes for good: nothing can sign with it again.
    if (!app.id.isEmpty())
        QDir(certDir(app.id)).removeRecursively();
    for (const Entry &e : app.entries)
        removeIcon(e.icon);
    // Only the app's own folder, which uQexec made, and to the trash so it can come back
    // (Lutris #1878 and #4314 deleted whole home folders).
    if (QFileInfo::exists(app.dir()) && !QFile::moveToTrash(app.dir())) {
        if (error) *error = QStringLiteral("could not move %1 to the trash").arg(app.dir());
        return false;
    }
    return true;
}

} // namespace uqexec
