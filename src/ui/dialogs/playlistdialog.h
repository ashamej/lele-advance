#pragma once

#include <QDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QString>
#include <QTextEdit>

class PlaylistDialog : public QDialog {
    Q_OBJECT
public:
    explicit PlaylistDialog(const QString &windowTitle,
                            const QString &initialName = QString(),
                            const QString &initialDesc = QString(),
                            const QString &initialAccent = QStringLiteral("#18A89B"),
                            QWidget *parent = nullptr);

    QString playlistName() const { return m_nameEdit->text().trimmed(); }
    QString description() const { return m_descEdit->toPlainText().trimmed(); }
    QString accentColorHex() const { return m_selectedColor; }

private:
    QLineEdit *m_nameEdit = nullptr;
    QTextEdit *m_descEdit = nullptr;
    QLabel *m_errorLbl = nullptr;
    QPushButton *m_okBtn = nullptr;
    QString m_selectedColor;
};
