#pragma once

#include <QString>
#include <QStringList>

class CrashLogger {
public:
    static CrashLogger &instance();

    void install(const QString &appDataDir = QString());
    void uninstall();

    QString logsDir() const { return m_logsDir; }
    QString currentLogFile() const { return m_currentLogFile; }
    QString lastCrashFile() const { return m_lastCrashFile; }

    QStringList listCrashFiles() const;
    QStringList recentLogLines(int maxLines = 200) const;
    QString generateTestCrashReport(const QString &reason = QStringLiteral("Manual diagnostic self-test"));
    bool exportDiagnosticReport(const QString &destFilePath,
                                const QString &runtimeSnapshot = QString(),
                                QString *outError = nullptr) const;
    void recordMessage(const QString &level, const QString &message);

    // Internal hooks invoked from handlers
    void writeCrashFileNow(const QString &crashType,
                           const QString &detail,
                           const QString &stackTrace);

private:
    CrashLogger() = default;
    void pruneOldLogs();
    static QString captureStackTrace(int skipFrames = 1);

    QString m_logsDir;
    QString m_currentLogFile;
    QString m_lastCrashFile;
    bool m_installed = false;
};
