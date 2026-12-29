#include "ui/dialogs/playlistdialog.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

PlaylistDialog::PlaylistDialog(const QString &windowTitle,
                               const QString &initialName,
                               const QString &initialDesc,
                               const QString &initialAccent,
                               QWidget *parent)
    : QDialog(parent)
    , m_selectedColor(initialAccent)
{
    setWindowTitle(windowTitle);
    setModal(true);
    setFixedWidth(400);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 18, 20, 18);
    root->setSpacing(12);

    auto *form = new QFormLayout();
    form->setSpacing(10);

    m_nameEdit = new QLineEdit(initialName, this);
    m_nameEdit->setPlaceholderText(QStringLiteral("输入歌单名称（必填，1–128 字符）"));
    form->addRow(QStringLiteral("歌单名称"), m_nameEdit);

    m_descEdit = new QTextEdit(this);
    m_descEdit->setPlainText(initialDesc);
    m_descEdit->setFixedHeight(76);
    m_descEdit->setPlaceholderText(QStringLiteral("可选：写一句歌单简介"));
    form->addRow(QStringLiteral("歌单简介"), m_descEdit);

    auto *colorRow = new QHBoxLayout();
    colorRow->setSpacing(8);
    const QStringList colors = {
        QStringLiteral("#FF5D5D"), QStringLiteral("#18A89B"), QStringLiteral("#F5C438"),
        QStringLiteral("#1D54C8"), QStringLiteral("#9C5E44"), QStringLiteral("#2D7D9A")
    };
    QVector<QPushButton *> colorBtns;
    for (const QString &hex : colors) {
        auto *cb = new QPushButton(this);
        cb->setFixedSize(26, 26);
        cb->setCursor(Qt::PointingHandCursor);
        cb->setProperty("colorHex", hex);
        colorBtns.append(cb);
        colorRow->addWidget(cb);
    }
    colorRow->addStretch();
    auto refreshColors = [this, colorBtns]() {
        for (QPushButton *cb : colorBtns) {
            const QString hex = cb->property("colorHex").toString();
            const bool active = (hex.compare(m_selectedColor, Qt::CaseInsensitive) == 0);
            cb->setStyleSheet(QStringLiteral("background-color: %1; border-radius: 13px; border: %2px solid #1E1B24;")
                                  .arg(hex, active ? QStringLiteral("3") : QStringLiteral("1")));
        }
    };
    for (QPushButton *cb : colorBtns) {
        connect(cb, &QPushButton::clicked, this, [this, cb, refreshColors]() {
            m_selectedColor = cb->property("colorHex").toString();
            refreshColors();
        });
    }
    refreshColors();
    form->addRow(QStringLiteral("强调色"), colorRow);

    root->addLayout(form);

    m_errorLbl = new QLabel(QStringLiteral("E4101：歌单名称不能为空"), this);
    m_errorLbl->setStyleSheet(QStringLiteral("color: #B42318; font-size: 12px;"));
    m_errorLbl->hide();
    root->addWidget(m_errorLbl);

    auto *btns = new QHBoxLayout();
    btns->addStretch();
    auto *cancelBtn = new QPushButton(QStringLiteral("取消"), this);
    m_okBtn = new QPushButton(QStringLiteral("确认保存"), this);
    m_okBtn->setObjectName(QStringLiteral("PrimaryButton"));
    btns->addWidget(cancelBtn);
    btns->addWidget(m_okBtn);
    root->addLayout(btns);

    auto validate = [this]() {
        const bool ok = !m_nameEdit->text().trimmed().isEmpty();
        m_okBtn->setEnabled(ok);
        m_errorLbl->setVisible(!ok);
    };
    connect(m_nameEdit, &QLineEdit::textChanged, this, validate);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_okBtn, &QPushButton::clicked, this, &QDialog::accept);
    validate();
}
