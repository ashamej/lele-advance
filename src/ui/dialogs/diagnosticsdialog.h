#pragma once

#include <QDialog>
#include <QLabel>
#include <QPlainTextEdit>
#include <QString>

class DiagnosticsDialog : public QDialog {
    Q_OBJECT
public:
    explicit DiagnosticsDialog(const QString &runtimeSnapshot, QWidget *parent = nullptr);

private:
    void refreshPreview();
    void onExportLog();
    void onGenerateTestCrash();
    void onOpenLogDir();

    QString m_runtimeSnapshot;
    QLabel *m_summaryLbl = nullptr;
    QLabel *m_statusLbl = nullptr;
    QPlainTextEdit *m_previewEdit = nullptr;
};
