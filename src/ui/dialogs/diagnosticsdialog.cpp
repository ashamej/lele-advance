#include "ui/dialogs/diagnosticsdialog.h"
#include "core/diagnostics/crashlogger.h"

#include <QDateTime>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFont>
#include <QHBoxLayout>
#include <QPushButton>
#include <QStandardPaths>
#include <QUrl>
#include <QVBoxLayout>

DiagnosticsDialog::DiagnosticsDialog(const QString &runtimeSnapshot, QWidget *parent)
    : QDialog(parent)
    , m_runtimeSnapshot(runtimeSnapshot)
{
    setWindowTitle(QStringLiteral("诊断与崩溃日志导出"));
    setModal(true);
    resize(640, 480);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 16);
    root->setSpacing(10);

    m_summaryLbl = new QLabel(this);
    m_summaryLbl->setWordWrap(true);
    m_summaryLbl->setStyleSheet(QStringLiteral("font-size: 12px; color: #52525B;"));
    root->addWidget(m_summaryLbl);

    m_previewEdit = new QPlainTextEdit(this);
    m_previewEdit->setReadOnly(true);
    QFont mono(QStringLiteral("Cascadia Mono"), 9);
    mono.setStyleHint(QFont::Monospace);
    m_previewEdit->setFont(mono);
    root->addWidget(m_previewEdit, 1);

    m_statusLbl = new QLabel(QStringLiteral("提示：程序已启用 Qt 消息、C++ terminate 与 Windows SEH 异常崩溃捕获。"), this);
    m_statusLbl->setWordWrap(true);
    m_statusLbl->setStyleSheet(QStringLiteral("font-size: 12px; color: #52525B;"));
    root->addWidget(m_statusLbl);

    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);

    auto *testBtn = new QPushButton(QStringLiteral("生成测试崩溃记录"), this);
    connect(testBtn, &QPushButton::clicked, this, &DiagnosticsDialog::onGenerateTestCrash);
    btnRow->addWidget(testBtn);

    auto *openDirBtn = new QPushButton(QStringLiteral("打开日志目录"), this);
    connect(openDirBtn, &QPushButton::clicked, this, &DiagnosticsDialog::onOpenLogDir);
    btnRow->addWidget(openDirBtn);

    btnRow->addStretch();

    auto *closeBtn = new QPushButton(QStringLiteral("关闭"), this);
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    btnRow->addWidget(closeBtn);

    auto *exportBtn = new QPushButton(QStringLiteral("导出崩溃与诊断日志..."), this);
    exportBtn->setObjectName(QStringLiteral("PrimaryButton"));
    connect(exportBtn, &QPushButton::clicked, this, &DiagnosticsDialog::onExportLog);
    btnRow->addWidget(exportBtn);

    root->addLayout(btnRow);

    refreshPreview();
}

void DiagnosticsDialog::refreshPreview()
{
    const auto &logger = CrashLogger::instance();
    const QStringList crashes = logger.listCrashFiles();
    m_summaryLbl->setText(
        QStringLiteral("日志目录：%1\n已捕获崩溃报告：%2 份 | 当前运行日志：%3")
            .arg(logger.logsDir())
            .arg(crashes.size())
            .arg(logger.currentLogFile()));

    QString preview;
    if (!m_runtimeSnapshot.trimmed().isEmpty()) {
        preview += QStringLiteral("=== 运行时状态快照 ===\n%1\n\n").arg(m_runtimeSnapshot.trimmed());
    }
    preview += QStringLiteral("=== 崩溃文件列表 (%1) ===\n").arg(crashes.size());
    if (crashes.isEmpty()) {
        preview += QStringLiteral("  暂无崩溃记录\n");
    } else {
        for (const QString &cf : crashes) {
            preview += QStringLiteral("  * %1\n").arg(cf);
        }
    }
    preview += QStringLiteral("\n=== 最近运行日志（最多 120 行） ===\n");
    preview += logger.recentLogLines(120).join(QLatin1Char('\n'));
    m_previewEdit->setPlainText(preview);
}

void DiagnosticsDialog::onExportLog()
{
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"));
    const QString defaultName = QStringLiteral("LelePulse_CrashReport_%1.log").arg(stamp);
    const QString defaultPath = QDir(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation))
                                    .filePath(defaultName);
    const QString dest = QFileDialog::getSaveFileName(
        this, QStringLiteral("导出崩溃与诊断日志"), defaultPath,
        QStringLiteral("日志文件 (*.log *.txt);;所有文件 (*.*)"));
    if (dest.isEmpty()) {
        return;
    }

    QString err;
    if (CrashLogger::instance().exportDiagnosticReport(dest, m_runtimeSnapshot, &err)) {
        m_statusLbl->setText(QStringLiteral("导出成功：%1").arg(dest));
        m_statusLbl->setStyleSheet(QStringLiteral("font-size: 12px; color: #0F766E; font-weight: 600;"));
    } else {
        m_statusLbl->setText(QStringLiteral("导出失败：%1").arg(err));
        m_statusLbl->setStyleSheet(QStringLiteral("font-size: 12px; color: #B42318;"));
    }
}

void DiagnosticsDialog::onGenerateTestCrash()
{
    const QString path = CrashLogger::instance().generateTestCrashReport(
        QStringLiteral("用户在诊断窗口手动触发测试崩溃快照"));
    refreshPreview();
    m_statusLbl->setText(QStringLiteral("已生成测试崩溃记录（含实时堆栈）：%1").arg(path));
    m_statusLbl->setStyleSheet(QStringLiteral("font-size: 12px; color: #0F766E; font-weight: 600;"));
}

void DiagnosticsDialog::onOpenLogDir()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(CrashLogger::instance().logsDir()));
}
