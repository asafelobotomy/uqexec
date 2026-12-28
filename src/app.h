// The glue between the window and uqexec_core: the installed apps, installing with visible
// steps, permissions and settings. QML sees it as the `App` singleton.
#pragma once

#include "installer.h"
#include "theme.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class QQmlEngine;
class QJSEngine;

namespace uqexec {

class App : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(uqtheme::Watcher *theme READ theme CONSTANT)
    Q_PROPERTY(QVariantList apps READ apps NOTIFY appsChanged)
    Q_PROPERTY(QVariantMap config READ config NOTIFY configChanged)
    /// The same for a new install: the settings mark what differs.
    Q_PROPERTY(QVariantMap configDefaults READ configDefaults CONSTANT)
    Q_PROPERTY(QVariantMap doctor READ doctor NOTIFY configChanged)
    /// {builtin, discrete}: the names of the two graphics cards, "" where there is no choice.
    Q_PROPERTY(QVariantMap cards READ cards CONSTANT)
    Q_PROPERTY(QVariantList folderChoices READ folderChoices CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    // The install in progress: running, its step (prefix, installer, entries, done), what it
    // says, the last lines of output, and how it ended.
    Q_PROPERTY(bool installing READ installing NOTIFY installChanged)
    Q_PROPERTY(QString installStep READ installStep NOTIFY installChanged)
    Q_PROPERTY(QString installText READ installText NOTIFY installChanged)
    Q_PROPERTY(QString installLog READ installLog NOTIFY installChanged)
    Q_PROPERTY(QString installError READ installError NOTIFY installChanged)
    Q_PROPERTY(QString installedId READ installedId NOTIFY installChanged)
    // The file the window was opened with ({path, name, installer, windows}), or {}.
    Q_PROPERTY(QVariantMap pending READ pending NOTIFY pendingChanged)
    Q_PROPERTY(QString startApp READ startApp CONSTANT)

public:
    App(const QString &file, const QString &startApp, QObject *parent = nullptr);
    ~App() override;
    static App *create(QQmlEngine *, QJSEngine *);

    uqtheme::Watcher *theme() { return &m_theme; }
    QVariantList apps() const { return m_apps; }
    QVariantMap config() const;
    QVariantMap configDefaults() const;
    QVariantMap doctor() const;
    QVariantMap cards() const;
    QVariantList folderChoices() const;
    QString version() const { return QStringLiteral(UQEXEC_VERSION); }
    bool installing() const { return m_installer.isRunning(); }
    QString installStep() const { return m_step; }
    QString installText() const { return m_stepText; }
    QString installLog() const { return m_log.join(u'\n'); }
    QString installError() const { return m_error; }
    QString installedId() const { return m_installedId; }
    QVariantMap pending() const { return m_pending; }
    QString startApp() const { return m_startApp; }

    /// {path, name, installer, windows, msi} for a file or file:// URL.
    Q_INVOKABLE QVariantMap inspect(const QString &pathOrUrl) const;
    Q_INVOKABLE void setPending(const QString &pathOrUrl);
    Q_INVOKABLE void clearPending();
    Q_INVOKABLE void install(const QString &pathOrUrl, const QString &name, const QString &runner, bool portable);
    Q_INVOKABLE void cancelInstall();
    Q_INVOKABLE void dismissInstall();
    /// Runs a file once in the shared run-once sandbox, in the background.
    Q_INVOKABLE void runOnce(const QString &pathOrUrl);

    Q_INVOKABLE QVariantMap app(const QString &id) const;
    Q_INVOKABLE void launch(const QString &id, int entry);
    Q_INVOKABLE void tool(const QString &id, const QString &tool);
    /// Certificates the app could have Linux trust (certstore.h), and trusting one (asks for the
    /// password through pkexec, so it runs on its own; "" = the one uQexec made).
    Q_INVOKABLE QVariantList certs(const QString &id) const;
    Q_INVOKABLE void trustCert(const QString &id, const QString &thumbprint, bool on);
    /// oysterAV looks at all of the app's files again, in the background (`uqexec check --all`).
    Q_INVOKABLE void checkApp(const QString &id);
    /// Each returns "" when it applied, else what went wrong.
    Q_INVOKABLE QString setPerm(const QString &id, const QString &assignment);
    Q_INVOKABLE QString set(const QString &id, const QString &key, const QString &value);
    Q_INVOKABLE QString addProgram(const QString &id, const QString &pathOrUrl);
    Q_INVOKABLE QString removeEntry(const QString &id, int entry);
    Q_INVOKABLE QString remove(const QString &id);
    Q_INVOKABLE QString setConfig(const QString &key, const QString &value);
    /// The app's C: drive as a file:// URL, for a folder dialog to start in.
    Q_INVOKABLE QString driveUrl(const QString &id) const;
    /// A file:// URL for the biggest size of an installed icon, or "".
    Q_INVOKABLE QString iconUrl(const QString &icon) const;
    Q_INVOKABLE void refresh();

signals:
    void appsChanged();
    void configChanged();
    void installChanged();
    void pendingChanged();
    void message(const QString &text);

private:
    void startDetached(const QStringList &args);

    uqtheme::Watcher m_theme;
    Installer m_installer;
    QVariantList m_apps;
    QVariantMap m_pending;
    QString m_startApp;
    QString m_step, m_stepText, m_error, m_installedId;
    QStringList m_log;
    QFileSystemWatcher m_watch;
    QTimer m_reload;
};

} // namespace uqexec
