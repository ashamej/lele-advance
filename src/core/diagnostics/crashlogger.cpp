#include "core/diagnostics/crashlogger.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QSaveFile>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTextStream>
#include <QVector>
#include <exception>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dbghelp.h>
#endif

namespace {

constexpr int kMaxRingLines = 2000;
QMutex g_logMutex;
QStringList g_ringBuffer;
QtMessageHandler g_prevHandler = nullptr;
std::terminate_handler g_prevTerminate = nullptr;
#ifdef Q_OS_WIN
LPTOP_LEVEL_EXCEPTION_FILTER g_prevFilter = nullptr;

QString exceptionCodeName(DWORD code)
{
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: return QStringLiteral("EXCEPTION_ACCESS_VIOLATION (0xC0000005)");
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return QStringLiteral("EXCEPTION_ARRAY_BOUNDS_EXCEEDED (0xC000008C)");
    case EXCEPTION_BREAKPOINT: return QStringLiteral("EXCEPTION_BREAKPOINT (0x80000003)");
    case EXCEPTION_DATATYPE_MISALIGNMENT: return QStringLiteral("EXCEPTION_DATATYPE_MISALIGNMENT (0x80000002)");
    case EXCEPTION_FLT_DIVIDE_BY_ZERO: return QStringLiteral("EXCEPTION_FLT_DIVIDE_BY_ZERO (0xC000008E)");
    case EXCEPTION_ILLEGAL_INSTRUCTION: return QStringLiteral("EXCEPTION_ILLEGAL_INSTRUCTION (0xC000001D)");
    case EXCEPTION_IN_PAGE_ERROR: return QStringLiteral("EXCEPTION_IN_PAGE_ERROR (0xC0000006)");
    case EXCEPTION_INT_DIVIDE_BY_ZERO: return QStringLiteral("EXCEPTION_INT_DIVIDE_BY_ZERO (0xC0000094)");
    case EXCEPTION_INVALID_DISPOSITION: return QStringLiteral("EXCEPTION_INVALID_DISPOSITION (0xC0000026)");
    case EXCEPTION_STACK_OVERFLOW: return QStringLiteral("EXCEPTION_STACK_OVERFLOW (0xC00000FD)");
    default:
        return QStringLiteral("0x%1").arg(quint64(code), 8, 16, QLatin1Char('0')).toUpper();
    }
}

LONG WINAPI unhandledSehFilter(EXCEPTION_POINTERS *exInfo)
{
    QString detail = QStringLiteral("Unknown structured exception");
    QString stack;
    if (exInfo && exInfo->ExceptionRecord) {
        const auto *rec = exInfo->ExceptionRecord;
        detail = QStringLiteral("Code: %1 | Address: 0x%2 | Flags: 0x%3")
                     .arg(exceptionCodeName(rec->ExceptionCode))
                     .arg(quintptr(rec->ExceptionAddress), sizeof(void *) * 2, 16, QLatin1Char('0'))
                     .arg(quint64(rec->ExceptionFlags), 8, 16, QLatin1Char('0'));
    }

    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES | SYMOPT_UNDNAME);
    const BOOL symReady = SymInitialize(proc, nullptr, TRUE);

    void *frames[64];
    const USHORT frameCount = CaptureStackBackTrace(0, 64, frames, nullptr);
    for (USHORT i = 0; i < frameCount; ++i) {
        const DWORD64 addr = DWORD64(frames[i]);
        QString line = QStringLiteral("  #%1  0x%2")
                           .arg(i, 2, 10, QLatin1Char('0'))
                           .arg(addr, sizeof(void *) * 2, 16, QLatin1Char('0'));
        if (symReady) {
            alignas(SYMBOL_INFO) char symBuf[sizeof(SYMBOL_INFO) + MAX_SYM_NAME];
            auto *sym = reinterpret_cast<SYMBOL_INFO *>(symBuf);
            sym->SizeOfStruct = sizeof(SYMBOL_INFO);
            sym->MaxNameLen = MAX_SYM_NAME;
            DWORD64 disp = 0;
            if (SymFromAddr(proc, addr, &disp, sym)) {
                line += QStringLiteral("  %1 + 0x%2")
                            .arg(QString::fromLocal8Bit(sym->Name))
                            .arg(disp, 0, 16);
            }
            IMAGEHLP_MODULE64 modInfo{};
            modInfo.SizeOfStruct = sizeof(modInfo);
            if (SymGetModuleInfo64(proc, addr, &modInfo)) {
                line += QStringLiteral("  [%1]").arg(QString::fromLocal8Bit(modInfo.ModuleName));
            }
        }
        stack += line + QLatin1Char('\n');
    }
    if (symReady) {
        SymCleanup(proc);
    }

    CrashLogger::instance().writeCrashFileNow(QStringLiteral("WINDOWS_SEH_EXCEPTION"), detail, stack);
    if (g_prevFilter) {
        return g_prevFilter(exInfo);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}
#endif

void qtMessageHook(QtMsgType type, const QMessageLogContext &ctx, const QString &msg)
{
    QString level;
    switch (type) {
    case QtDebugMsg: level = QStringLiteral("DEBUG"); break;
    case QtInfoMsg: level = QStringLiteral("INFO "); break;
    case QtWarningMsg: level = QStringLiteral("WARN "); break;
    case QtCriticalMsg: level = QStringLiteral("CRIT "); break;
    case QtFatalMsg: level = QStringLiteral("FATAL"); break;
    }

    QString formatted = msg;
    if (ctx.category && qstrcmp(ctx.category, "default") != 0) {
        formatted = QStringLiteral("[%1] %2").arg(QString::fromLatin1(ctx.category), msg);
    }
    CrashLogger::instance().recordMessage(level, formatted);

    if (type == QtFatalMsg) {
        CrashLogger::instance().writeCrashFileNow(
            QStringLiteral("QT_FATAL_MESSAGE"), formatted, QStringLiteral("  (Triggered via qFatal)"));
    }
    if (g_prevHandler) {
        g_prevHandler(type, ctx, msg);
    }
}

void stdTerminateHook()
{
    QString detail = QStringLiteral("Unhandled C++ exception or std::terminate()");
    try {
        std::exception_ptr eptr = std::current_exception();
        if (eptr) {
            std::rethrow_exception(eptr);
        }
    } catch (const std::exception &ex) {
        detail = QStringLiteral("std::exception: %1").arg(QString::fromUtf8(ex.what()));
    } catch (...) {
        detail = QStringLiteral("Non-standard C++ exception caught in std::terminate");
    }

    QString stack;
#ifdef Q_OS_WIN
    void *frames[64];
    const USHORT n = CaptureStackBackTrace(0, 64, frames, nullptr);
    for (USHORT i = 0; i < n; ++i) {
        stack += QStringLiteral("  #%1  0x%2\n")
                     .arg(i, 2, 10, QLatin1Char('0'))
                     .arg(quintptr(frames[i]), sizeof(void *) * 2, 16, QLatin1Char('0'));
    }
#endif
    CrashLogger::instance().writeCrashFileNow(QStringLiteral("CPP_TERMINATE"), detail, stack);

    if (g_prevTerminate) {
        g_prevTerminate();
    }
    std::abort();
}

} // namespace

CrashLogger &CrashLogger::instance()
{
    static CrashLogger inst;
    return inst;
}

void CrashLogger::install(const QString &appDataDir)
{
    QString baseDir = appDataDir;
    if (baseDir.isEmpty()) {
        baseDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
    m_logsDir = QDir(baseDir).filePath(QStringLiteral("logs"));
    QDir().mkpath(m_logsDir);

    const QString dateTag = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd"));
    m_currentLogFile = QDir(m_logsDir).filePath(QStringLiteral("app_%1.log").arg(dateTag));

    pruneOldLogs();

    if (!m_installed) {
        g_prevHandler = qInstallMessageHandler(qtMessageHook);
        g_prevTerminate = std::set_terminate(stdTerminateHook);
#ifdef Q_OS_WIN
        g_prevFilter = SetUnhandledExceptionFilter(unhandledSehFilter);
#endif
        m_installed = true;
    }

    recordMessage(QStringLiteral("INFO "),
                  QStringLiteral("CrashLogger initialized | Qt %1 | %2 | %3")
                      .arg(QString::fromLatin1(qVersion()),
                           QSysInfo::prettyProductName(),
                           QSysInfo::currentCpuArchitecture()));
}

void CrashLogger::uninstall()
{
    if (!m_installed) {
        return;
    }
    qInstallMessageHandler(g_prevHandler);
    std::set_terminate(g_prevTerminate);
#ifdef Q_OS_WIN
    SetUnhandledExceptionFilter(g_prevFilter);
#endif
    m_installed = false;
}

void CrashLogger::pruneOldLogs()
{
    QDir dir(m_logsDir);
    const QDateTime cutoff = QDateTime::currentDateTime().addDays(-7);
    const QFileInfoList appLogs = dir.entryInfoList({QStringLiteral("app_*.log")}, QDir::Files);
    for (const QFileInfo &fi : appLogs) {
        if (fi.lastModified() < cutoff) {
            QFile::remove(fi.absoluteFilePath());
        }
    }
}

void CrashLogger::recordMessage(const QString &level, const QString &message)
{
    const QString ts = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
    const QString line = QStringLiteral("[%1] [%2] %3").arg(ts, level, message);

    QMutexLocker locker(&g_logMutex);
    g_ringBuffer.append(line);
    if (g_ringBuffer.size() > kMaxRingLines) {
        g_ringBuffer.remove(0, g_ringBuffer.size() - kMaxRingLines);
    }
    if (!m_currentLogFile.isEmpty()) {
        QFile f(m_currentLogFile);
        if (f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
            QTextStream out(&f);
            out.setEncoding(QStringConverter::Utf8);
            out << line << '\n';
        }
    }
}

QString CrashLogger::captureStackTrace(int skipFrames)
{
    QString out;
#ifdef Q_OS_WIN
    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME);
    const BOOL symReady = SymInitialize(proc, nullptr, TRUE);

    void *frames[64];
    const USHORT count = CaptureStackBackTrace(DWORD(skipFrames), 64, frames, nullptr);
    for (USHORT i = 0; i < count; ++i) {
        const DWORD64 addr = DWORD64(frames[i]);
        QString line = QStringLiteral("  #%1  0x%2")
                           .arg(i, 2, 10, QLatin1Char('0'))
                           .arg(addr, sizeof(void *) * 2, 16, QLatin1Char('0'));
        if (symReady) {
            alignas(SYMBOL_INFO) char symBuf[sizeof(SYMBOL_INFO) + MAX_SYM_NAME];
            auto *sym = reinterpret_cast<SYMBOL_INFO *>(symBuf);
            sym->SizeOfStruct = sizeof(SYMBOL_INFO);
            sym->MaxNameLen = MAX_SYM_NAME;
            DWORD64 disp = 0;
            if (SymFromAddr(proc, addr, &disp, sym)) {
                line += QStringLiteral("  %1 + 0x%2")
                            .arg(QString::fromLocal8Bit(sym->Name))
                            .arg(disp, 0, 16);
            }
            IMAGEHLP_MODULE64 modInfo{};
            modInfo.SizeOfStruct = sizeof(modInfo);
            if (SymGetModuleInfo64(proc, addr, &modInfo)) {
                line += QStringLiteral("  [%1]").arg(QString::fromLocal8Bit(modInfo.ModuleName));
            }
        }
        out += line + QLatin1Char('\n');
    }
    if (symReady) {
        SymCleanup(proc);
    }
#else
    Q_UNUSED(skipFrames);
    out = QStringLiteral("  (Stack capture not implemented on this platform)\n");
#endif
    return out;
}

void CrashLogger::writeCrashFileNow(const QString &crashType,
                                    const QString &detail,
                                    const QString &stackTrace)
{
    if (m_logsDir.isEmpty()) {
        m_logsDir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
                        .filePath(QStringLiteral("logs"));
    }
    QDir().mkpath(m_logsDir);

    const QDateTime now = QDateTime::currentDateTime();
    const QString fileName = QStringLiteral("crash_%1_%2.log")
                                 .arg(now.toString(QStringLiteral("yyyyMMdd_HHmmss")),
                                      QString::number(now.time().msec(), 10).rightJustified(3, QLatin1Char('0')));
    const QString path = QDir(m_logsDir).filePath(fileName);

    QString content;
    content += QStringLiteral("============================================================\n");
    content += QStringLiteral("Lele Pulse Crash Report\n");
    content += QStringLiteral("============================================================\n");
    content += QStringLiteral("Timestamp : %1\n").arg(now.toString(Qt::ISODateWithMs));
    content += QStringLiteral("Type      : %1\n").arg(crashType);
    content += QStringLiteral("Detail    : %1\n").arg(detail);
    content += QStringLiteral("OS        : %1 (%2)\n").arg(QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture());
    content += QStringLiteral("Qt        : %1 (compiled %2)\n").arg(QString::fromLatin1(qVersion()), QStringLiteral(QT_VERSION_STR));
    content += QStringLiteral("App Path  : %1\n").arg(QCoreApplication::applicationFilePath());
    content += QStringLiteral("Build     : %1 %2\n").arg(QStringLiteral(__DATE__), QStringLiteral(__TIME__));
    content += QStringLiteral("\n--- Stack Trace ---\n");
    content += stackTrace.isEmpty() ? QStringLiteral("  (No stack frames captured)\n") : stackTrace;

    QMutexLocker locker(&g_logMutex);
    content += QStringLiteral("\n--- Recent Log Tail (last %1 entries) ---\n").arg(qMin(80, g_ringBuffer.size()));
    const int start = qMax(0, g_ringBuffer.size() - 80);
    for (int i = start; i < g_ringBuffer.size(); ++i) {
        content += g_ringBuffer[i] + QLatin1Char('\n');
    }

    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        QTextStream out(&f);
        out.setEncoding(QStringConverter::Utf8);
        out << content;
        f.flush();
    }
    m_lastCrashFile = path;
}

QStringList CrashLogger::listCrashFiles() const
{
    if (m_logsDir.isEmpty()) {
        return {};
    }
    QDir dir(m_logsDir);
    const QFileInfoList list = dir.entryInfoList(
        {QStringLiteral("crash_*.log")}, QDir::Files, QDir::Time);
    QStringList paths;
    paths.reserve(list.size());
    for (const QFileInfo &fi : list) {
        paths.append(fi.absoluteFilePath());
    }
    return paths;
}

QStringList CrashLogger::recentLogLines(int maxLines) const
{
    QMutexLocker locker(&g_logMutex);
    if (maxLines <= 0 || g_ringBuffer.isEmpty()) {
        return {};
    }
    const int start = qMax(0, g_ringBuffer.size() - maxLines);
    return g_ringBuffer.mid(start);
}

QString CrashLogger::generateTestCrashReport(const QString &reason)
{
    const QString stack = captureStackTrace(1);
    writeCrashFileNow(QStringLiteral("DIAGNOSTIC_TEST_CRASH"), reason, stack);
    recordMessage(QStringLiteral("WARN "), QStringLiteral("Generated diagnostic test crash log: %1").arg(m_lastCrashFile));
    return m_lastCrashFile;
}

bool CrashLogger::exportDiagnosticReport(const QString &destFilePath,
                                         const QString &runtimeSnapshot,
                                         QString *outError) const
{
    if (destFilePath.trimmed().isEmpty()) {
        if (outError) {
            *outError = QStringLiteral("目标导出路径为空");
        }
        return false;
    }

    QString report;
    report += QStringLiteral("================================================================\n");
    report += QStringLiteral("乐乐声场 · Lele Pulse 崩溃与诊断报告\n");
    report += QStringLiteral("================================================================\n");
    report += QStringLiteral("导出时间  : %1\n").arg(QDateTime::currentDateTime().toString(Qt::ISODateWithMs));
    report += QStringLiteral("操作系统  : %1 (%2)\n").arg(QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture());
    report += QStringLiteral("内核版本  : %1\n").arg(QSysInfo::kernelVersion());
    report += QStringLiteral("Qt 版本   : %1 (编译版本 %2)\n").arg(QString::fromLatin1(qVersion()), QStringLiteral(QT_VERSION_STR));
    report += QStringLiteral("程序路径  : %1\n").arg(QCoreApplication::applicationFilePath());
    report += QStringLiteral("日志目录  : %1\n").arg(m_logsDir);
    report += QStringLiteral("编译时间  : %1 %2\n").arg(QStringLiteral(__DATE__), QStringLiteral(__TIME__));

    if (!runtimeSnapshot.trimmed().isEmpty()) {
        report += QStringLiteral("\n--- 运行时状态快照 ---\n");
        report += runtimeSnapshot.trimmed() + QLatin1Char('\n');
    }

    const QStringList crashes = listCrashFiles();
    report += QStringLiteral("\n--- 历史崩溃记录（共 %1 份）---\n").arg(crashes.size());
    if (crashes.isEmpty()) {
        report += QStringLiteral("未检测到未捕获崩溃记录。\n");
    } else {
        for (const QString &cf : crashes) {
            QFileInfo fi(cf);
            report += QStringLiteral("  * %1 (%2 bytes, %3)\n")
                          .arg(fi.fileName())
                          .arg(fi.size())
                          .arg(fi.lastModified().toString(Qt::ISODate));
        }
        // Embed latest crash report body in full
        QFile latest(crashes.first());
        if (latest.open(QIODevice::ReadOnly | QIODevice::Text)) {
            report += QStringLiteral("\n--- 最新崩溃报告详情 (%1) ---\n").arg(QFileInfo(crashes.first()).fileName());
            report += QString::fromUtf8(latest.readAll()) + QLatin1Char('\n');
        }
    }

    report += QStringLiteral("\n--- 最近运行日志 ---\n");
    const QStringList lines = recentLogLines(500);
    if (lines.isEmpty()) {
        report += QStringLiteral("(暂无运行日志)\n");
    } else {
        report += lines.join(QLatin1Char('\n')) + QLatin1Char('\n');
    }

    QFileInfo destInfo(destFilePath);
    QDir().mkpath(destInfo.absolutePath());
    QSaveFile sf(destFilePath);
    if (!sf.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        if (outError) {
            *outError = QStringLiteral("无法写入目标文件：%1").arg(sf.errorString());
        }
        return false;
    }
    sf.write(report.toUtf8());
    if (!sf.commit()) {
        if (outError) {
            *outError = QStringLiteral("保存导出文件失败：%1").arg(sf.errorString());
        }
        return false;
    }
    return true;
}
