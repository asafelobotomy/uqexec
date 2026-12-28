#include "app.h"
#include "avcheck.h"
#include "clijson.h"
#include "config.h"
#include "desktop.h"
#include "paths.h"
#include "certstore.h"
#include "localcert.h"
#include "peinfo.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJSEngine>
#include <QProcess>
#include <QUrl>

namespace uqexec {

static App *s_instance = nullptr;

static QString localPath(const QString &pathOrUrl)
{
    return pathOrUrl.startsWith(QLatin1String("file:")) ? QUrl(pathOrUrl).toLocalFile() : pathOrUrl;
}

App::App(const QString &file, const QString &startApp, QObject *parent)
    : QObject(parent), m_startApp(startApp)
{
    s_instance = this;
    connect(&m_installer, &Installer::stage, this, [this](const QString &step, const QString &text) {
        m_step = step;
        m_stepText = text;
        emit installChanged();
    });
    connect(&m_installer, &Installer::output, this, [this](const QString &line) {
        if (line.isEmpty())
            return;
        m_log.append(line);
        while (m_log.size() > 6)
            m_log.removeFirst();
        emit installChanged();
    });
    connect(&m_installer, &Installer::finished, this, [this](bool ok, const QString &id, const QString &error) {
        m_step = ok ? QStringLiteral("done") : QStringLiteral("failed");
        m_error = error;
        m_installedId = id;
        refresh();
        emit installChanged();
    });
    // The CLI and other windows change apps too: follow the apps folder.
    m_reload.setSingleShot(true);
    m_reload.setInterval(300);
    connect(&m_reload, &QTimer::timeout, this, &App::refresh);
    QDir().mkpath(appsDir());
    m_watch.addPath(appsDir());
    connect(&m_watch, &QFileSystemWatcher::directoryChanged, &m_reload, qOverload<>(&QTimer::start));
    refresh();
    if (!file.isEmpty())
        setPending(file);
}

App::~App()
{
    if (s_instance == this)
        s_instance = nullptr;
}

App *App::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void App::refresh()
{
    QVariantList list;
    for (const AppRecord &a : AppRecord::all()) {
        if (a.id != QLatin1String("run-once"))
            list.append(appJson(a).toVariantMap());
    }
    m_apps = list;
    emit appsChanged();
}

static QVariantMap configMap(const Config &c)
{
    QVariantMap m;
    for (const QString &k : Config::keys())
        m.insert(k, c.get(k));
    m.insert(QStringLiteral("folderList"), c.perms.folders);
    return m;
}

QVariantMap App::config() const { return configMap(Config::load()); }

QVariantMap App::configDefaults() const { return configMap(Config()); }

QVariantMap App::doctor() const { return doctorJson().toVariantMap(); }

QVariantMap App::cards() const
{
    const QList<Card> all = GraphicsHost::current().cards;
    const auto name = [&all](const char *choice) {
        const int n = pickCard(all, QLatin1String(choice), true);
        return n < 0 ? QString() : all.at(n).name();
    };
    return {{QStringLiteral("builtin"), name("builtin")}, {QStringLiteral("discrete"), name("discrete")}};
}

QVariantList App::folderChoices() const
{
    QVariantList out;
    for (const QString &k : folderKeys())
        out.append(QVariantMap{{QStringLiteral("key"), k}, {QStringLiteral("label"), folderLabel(k)},
                               {QStringLiteral("path"), resolveFolder(k)}});
    return out;
}

QVariantMap App::inspect(const QString &pathOrUrl) const
{
    const QString path = QFileInfo(localPath(pathOrUrl)).absoluteFilePath();
    const ExeInfo i = inspectExe(path);
    return {{QStringLiteral("path"), path},
            {QStringLiteral("file"), QFileInfo(path).fileName()},
            {QStringLiteral("name"), i.displayName},
            {QStringLiteral("installer"), i.installer},
            {QStringLiteral("windows"), i.isWindows},
            {QStringLiteral("msi"), i.isMsi}};
}

void App::setPending(const QString &pathOrUrl)
{
    m_pending = inspect(pathOrUrl);
    emit pendingChanged();
}

void App::clearPending()
{
    m_pending.clear();
    emit pendingChanged();
}

void App::install(const QString &pathOrUrl, const QString &name, const QString &runner, bool portable)
{
    if (m_installer.isRunning())
        return;
    m_log.clear();
    m_error.clear();
    m_installedId.clear();
    m_step = QStringLiteral("prepare");
    m_stepText = QStringLiteral("Getting ready");
    InstallOptions opt;
    opt.name = name.trimmed();
    opt.runner = runner;
    opt.portable = portable;
    clearPending();
    m_installer.start(localPath(pathOrUrl), opt);
    emit installChanged();
}

void App::cancelInstall() { m_installer.cancel(); }

void App::dismissInstall()
{
    if (m_installer.isRunning())
        return;
    m_step.clear();
    m_error.clear();
    emit installChanged();
}

void App::startDetached(const QStringList &args)
{
    if (!QProcess::startDetached(QCoreApplication::applicationFilePath(), args))
        emit message(QStringLiteral("Couldn't start: uqexec %1").arg(args.join(u' ')));
}

void App::runOnce(const QString &pathOrUrl)
{
    clearPending();
    startDetached({QStringLiteral("run"), localPath(pathOrUrl)});
    emit message(QStringLiteral("Starting %1 once, in its own sandbox").arg(QFileInfo(localPath(pathOrUrl)).fileName()));
}

QVariantMap App::app(const QString &id) const
{
    for (const QVariant &v : m_apps) {
        if (v.toMap().value(QStringLiteral("id")).toString() == id)
            return v.toMap();
    }
    return {};
}

void App::launch(const QString &id, int entry)
{
    startDetached({QStringLiteral("launch"), id, QStringLiteral("--entry"), QString::number(entry)});
}

void App::tool(const QString &id, const QString &tool)
{
    startDetached({QStringLiteral("tool"), id, tool});
}

QVariantList App::certs(const QString &id) const
{
    AppRecord a;
    QVariantList out;
    if (AppRecord::load(id, &a))
        for (const CertEntry &c : appCerts(a))
            out.append(certJson(c).toVariantMap());
    return out;
}

void App::trustCert(const QString &id, const QString &thumbprint, bool on)
{
    QStringList args{QStringLiteral("trust"), id, on ? QStringLiteral("on") : QStringLiteral("off")};
    if (!thumbprint.isEmpty())
        args.append(thumbprint);
    startDetached(args);
}

void App::checkApp(const QString &id)
{
    startDetached({QStringLiteral("check"), id, QStringLiteral("--all")});
}

QString App::setPerm(const QString &id, const QString &assignment)
{
    AppRecord a;
    QString e;
    if (!AppRecord::load(id, &a, &e))
        return e;
    const Perms before = a.perms;
    if (e = a.perms.apply(assignment); !e.isEmpty())
        return e;
    // An app oysterAV flagged gets nothing more (avcheck.h).
    if (a.perms.grantsMoreThan(before) && !avAppClear(a, &e))
        return e;
    if (!a.save(&e))
        return e;
    refresh();
    return QString();
}

QString App::set(const QString &id, const QString &key, const QString &value)
{
    AppRecord a;
    QString e;
    if (!AppRecord::load(id, &a, &e))
        return e;
    if (key == QLatin1String("name") && !value.trimmed().isEmpty())
        a.name = value.trimmed();
    else if (key == QLatin1String("runner") && isRunner(value))
        a.runner = value;
    else if (key == QLatin1String("display") && (value == QLatin1String("auto") || value == QLatin1String("wayland")))
        a.display = value;
    else if (key == QLatin1String("proton"))
        a.proton = value.trimmed();
    else if (!a.graphics.set(key, value))
        return QStringLiteral("can't set %1 to %2").arg(key, value);
    if (!a.save(&e) || !writeDesktopFiles(a, &e))
        return e;
    refresh();
    return QString();
}

QString App::addProgram(const QString &id, const QString &pathOrUrl)
{
    AppRecord a;
    QString e;
    if (!AppRecord::load(id, &a, &e))
        return e;
    const QString path = localPath(pathOrUrl);
    if (!isInside(path, a.prefix()))
        return QStringLiteral("Pick a program inside %1's own C: drive").arg(a.name);
    if (!avAppClear(a, &e))
        return e;
    if (addEntry(a, path, QString(), &e) < 0)
        return e;
    refresh();
    return QString();
}

QString App::removeEntry(const QString &id, int entry)
{
    AppRecord a;
    QString e;
    if (!AppRecord::load(id, &a, &e))
        return e;
    if (entry < 0 || entry >= a.entries.size())
        return QStringLiteral("no such entry");
    a.entries.removeAt(entry);
    if (!a.save(&e) || !writeDesktopFiles(a, &e))
        return e;
    refresh();
    return QString();
}

QString App::remove(const QString &id)
{
    AppRecord a;
    QString e;
    if (!AppRecord::load(id, &a, &e))
        return e;
    if (!removeApp(a, &e))
        return e;
    refresh();
    return QString();
}

QString App::setConfig(const QString &key, const QString &value)
{
    Config c = Config::load();
    QString e = c.set(key, value);
    if (e.isEmpty() && !c.save(&e))
        return e;
    emit configChanged();
    return e;
}

QString App::driveUrl(const QString &id) const
{
    return QUrl::fromLocalFile(prefixDir(id) + QStringLiteral("/drive_c")).toString();
}

QString App::iconUrl(const QString &icon) const
{
    if (icon.isEmpty() || icon.contains(u'/'))
        return QString();
    for (const char *size : {"256x256", "128x128", "64x64", "48x48", "32x32"}) {
        const QString p = iconsDir() + u'/' + QLatin1String(size) + QStringLiteral("/apps/") + icon + QStringLiteral(".png");
        if (QFileInfo::exists(p))
            return QUrl::fromLocalFile(p).toString();
    }
    return QString();
}

} // namespace uqexec
